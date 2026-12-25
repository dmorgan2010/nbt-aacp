"""Compile the original NBT suite with NBTFoundry's standalone i686 QNX target."""
import os
import hashlib
import json
import sys
import urllib.request
import zipfile
from xml.etree import ElementTree as ET
from pathlib import Path
import subprocess
import tempfile

import build_all as stage
import build_qnx as suite
from foundry.target import HERE, SHARED, Target

ROOT = stage.ROOT
# The web service, and the SSH and SFTP servers that only it starts (docs/REMOTE.md)
OMITTED = {"nbt_remote", "dropbear", "sftp-server"}


class FoundryBuild(suite.Build):
    """Use upstream's source lists, options, checks and parallel job scheduling."""
    def __init__(self, base, log):
        self.target = Target(os.environ["NBT_TOOLCHAIN"], base / "stubs")

        def lookup(tool):
            return {"qcc": "foundry", "ntox86-ar": str(self.target.bin/"llvm-ar"),
                    "ntox86-strip": str(self.target.bin/"llvm-strip"),
                    "ntox86-nm": "nm", "ntox86-readelf": "readelf"}[tool]
        super().__init__(base/"work", base/"programs", log, min(6, os.cpu_count() or 2), lookup)
        self.out.mkdir(exist_ok=True)

    def commands(self, args, tmp):
        if args[0] != self.qcc:
            return [args]
        t = self.target
        cpp = "gcc_ntox86_cpp" in args[1]
        flags = [t.bin/("clang++" if cpp else "clang"), *(t.cxx if cpp else t.c),
                 "-I" + str(HERE/"include"), "-DHQRS_NO_SIMD"]
        rest = [a.removeprefix("-Wc,") for a in args[2:] if a != "-lang-c++"]
        if any(a.endswith(("nbt_iapgate.c", "nbt_keygen.c")) for a in rest):
            flags += ["-include", str(HERE/"include/qnx_x86.h")]
        if "aa_loader.c" in rest:   # Clang turns its string comparisons into memcmp, which LOADER_IMPORTS does not allow
            flags += ["-fno-builtin"]
        if any("lwip" in a for a in rest):
            flags += ["-Diovec=iovec"]
        if "-c" in rest:
            return [[*flags, *rest]]
        i = rest.index("-o")
        output = rest[i+1]
        del rest[i:i+2]
        inputs, sources = [], []
        for a in rest:
            if a.endswith((".c", ".cpp")):
                sources.append(a)
            elif a.endswith((".a", ".o")) or a.startswith(("-l", "-L")):
                inputs.append(a)
            elif a not in ("-shared", "-nostdlib", "-Wl,-z,defs"):
                flags.append(a)
        commands, objects = [], []
        for ix, source in enumerate(sources):
            obj = tmp / f"{ix}.o"
            objects.append(obj)
            commands.append([*flags, "-c", source, "-o", obj])
        if Path(output).name == "libNbtAndroidAutoMain.so":
            commands.append(t.plugin_link(objects[0], output))
        elif "-shared" in rest:
            libs = [] if "-nostdlib" in rest else ["-z", "defs", "-L" + str(t.qnx/"lib"), "-lc"]
            commands.append([t.bin/"ld.lld", *SHARED, *objects, *inputs, *libs, "-o", output])
        else:
            commands.append([t.bin/"ld.lld", *t.ld, *objects, *inputs, *t.libs, "-o", output])
        return commands

    def run_all(self, jobs, quiet=False):
        def run(job):
            args, cwd = job
            with tempfile.TemporaryDirectory() as tmp:
                record = ""
                for cmd in self.commands(args, Path(tmp)):
                    p = subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
                    record += "$ " + " ".join(map(str, cmd)) + "\n" + p.stdout.decode(errors="replace")
                    if p.returncode:
                        break
                return not p.returncode, record
        results = list(self.pool.map(run, jobs))
        for ok, record in results:
            self.log.write(record)
            if not ok and "probe-" not in record.split("\n", 1)[0]:
                print(record[-1500:], flush=True)
        self.log.flush()
        return [ok for ok, _ in results]


def public_identity(folder):
    # Public Android Auto reference credential specified by docs/DEVELOPMENT.md.
    # Never package keys from a developer's home directory or local/ folder.
    url = ("https://github.com/JayJay3071/nbt-android-auto/releases/download/"
           "v2026.11.28/NBT-AndroidAuto-Python-2026.11.28.zip")
    archive = folder / "reference.zip"
    urllib.request.urlretrieve(url, archive)
    if hashlib.sha256(archive.read_bytes()).hexdigest() != "a44a39c486a8a833d8889adbc2ea5556b29883738198966b5c6b8e425e594f6f":
        raise ValueError("Unexpected Android Auto reference archive")
    with zipfile.ZipFile(archive) as z:
        for name in ("cert.pem", "ca.pem", "key.pem"):
            (folder/name).write_bytes(z.read("NBT-AndroidAuto-Python-2026.11.28/payload/rt/" + name))


def package(base, target):
    commit = stage.git("rev-parse", "HEAD")
    resources = base / "plugin-resources"
    subprocess.run([sys.executable, ROOT/"src/idrive/make_aa_entry_resources.py", resources], check=True)
    # APS, syspage and thread status are unavailable in 1.5.0. Hide the web and SSH toggles.
    xml = resources / "NbtAndroidAuto.xml"
    tree = ET.parse(xml)
    for box, action in (("3300", "3301"), ("3303", "3304")):
        boxes = tree.findall(".//checkbox[@id='%s']" % box)
        if len(boxes) != 1 or boxes[0].get("action") != action:
            raise ValueError("Check the web service menu mapping")
        for parent in tree.iter():
            if boxes[0] in parent:
                parent.remove(boxes[0])
                break
    tree.write(xml, encoding="utf-8", xml_declaration=True)
    installer = ROOT / "installer"
    stage.local_setup.fetch_wifi_firmware()
    public_identity(base)
    subprocess.run([sys.executable, installer/"make_payload.py", "foundry-bench-" + commit[:12],
                    "--built", base, "--pem-dir", base, "--without-remote",
                    "--gauge", "7000", "6500"], check=True)
    subprocess.run([sys.executable, installer/"test_installer_guard.py"], check=True)
    payload = installer / "payload"
    manifest = json.loads((payload/"manifest.json").read_text())
    required = {kind + "/" + name for name, kind in stage.PROGRAMS.items()
                if kind != "test" and name not in OMITTED}
    required.add("slot/nbt_hmi_peek")
    names = {entry["source"] for entry in manifest["files"]}
    if manifest["layout"] != "slots" or not required <= names or len(names) != len(manifest["files"]):
        raise ValueError(f"Unexpected manifest, missing {required - names}")
    output = base / "NBT-CarPlay-foundry-bench.zip"
    with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED) as z:
        for entry in manifest["files"]:
            name = entry["source"]
            src = (payload/name).resolve()
            if not src.is_relative_to(payload) or src.name in OMITTED | {"password.txt", "web-server.sh"}:
                raise ValueError(name)
            data = src.read_bytes()
            if len(data) != entry["size"] or hashlib.sha256(data).hexdigest() != entry["sha256"]:
                raise ValueError("Checksum mismatch: " + name)
            if data.startswith(b"\x7fELF") and name not in required:
                raise ValueError("Unexpected ELF: " + name)
            z.writestr("payload/" + name, data)
        z.write(payload/"manifest.json", "payload/manifest.json")
        for name in ("nbt_aa_installer.py", "requirements.txt", "README.md", "build_mac.sh", "test_installer_guard.py"):
            z.write(installer/name, name)
        for name in ("LICENSE", "NOTICE.md", "LICENSE-GPL-3.0.txt", "docs/FOUNDRY.md"):
            z.write(ROOT/name, Path(name).name)
        target.notices(z, commit)
    print(output, hashlib.sha256(output.read_bytes()).hexdigest())


def main():
    base = ROOT / "build/foundry"
    work = base / "work"
    work.mkdir(parents=True, exist_ok=False)
    stage.fetch_nbt_aad(stage.NBT_AAD)
    s = stage.Stage(work)
    # Transport uses its own socket callbacks. The standalone headers omit netdb.h.
    stage.MBEDTLS_DISABLED.append("MBEDTLS_NET_C")
    stage.add_mbedtls(s)
    stage.add_nbt_aad(s, stage.NBT_AAD)
    stage.add_repo_sources(s)
    stage.add_ffmpeg(s)
    stage.add_carplay_deps(s)
    stage.add_wifi_deps(s)
    with (base/"build.log").open("w") as log:
        b = FoundryBuild(base, log)
        try:
            built = suite.compile_all(b, work, b.out, b.target.stubs, remote=False)
        finally:
            b.pool.shutdown()
    missing = (set(stage.PROGRAMS) | {"nbt_hmi_peek"}) - OMITTED - set(built)
    if missing:
        raise SystemExit("Incomplete build: " + ", ".join(sorted(missing)))
    for name in built:
        b.target.verify(b.out/name, name == "libNbtAndroidAutoMain.so")
    package(base, b.target)


if __name__ == "__main__":
    main()

# Experimental original NBT build

Push to `f10/build` or `next` to run **Original NBT**. After the host tests, **foundry** runs on Ubuntu. Its artifact contains the Python installer and the original NBT x86 payload. Extract the outer Actions archive to find the bench ZIP. The Windows **native** job remains an opt-in alternative with its own inputs.

No hardware validation has been performed. Use a recoverable bench before any car trial. The workflow never connects to a car or publishes a release.

## Inputs and checks

- The runner caches only the [NBTFoundry 1.5.0](https://github.com/NBTFoundry/toolchains/releases/tag/v1.5.0) Linux archive. Every run verifies its SHA-256 before extraction. The standalone i686 target provides Clang, LLD, runtime libraries and headers. NBT Manager is unnecessary.
- The existing dependency scripts verify the pinned sources. The installer uses the public Android Auto example identity documented in DEVELOPMENT.md, extracted from a hash-checked release. No personal credentials are needed.
- The linker uses temporary stubs generated from the original NBT plugin imports observed in valinet build 141 (`07f1c628`). No BMW files are bundled. An unexpected BMW import fails the build. Validate names, layouts, ownership and loading against the actual firmware before use.
- The job checks i386 ELF types, the QNX loader, HMI entry size and shared dependencies, package hashes and installer guards. It includes notices and records the commit in BENCH-ONLY.txt.

## The USB stick's file

Each run also uploads `NBT-USB-slot-B-<run>-<commit>` with `UPD12345.BIN` for slot B (`scripts/usb_package.py`): upstream's release, checked by its hash, with only `nbt_cluster` and the plugin from this build and the M gauge turned on. The start-up guard and the loader, which both slots share, stay upstream's. Copy `UPD12345.BIN` to an empty FAT32 stick.

## Differences from the SDP package

The package turns the M gauge on ([CLUSTER-GUIDANCE.md](CLUSTER-GUIDANCE.md#the-m-gauge)) for the F10 535i (N55, red line 7000 rpm): a full scale of 7000 and SHIFT from 6500 rpm. For another engine change `--gauge` in `scripts/build_foundry.py`. Each install, over SSH or by USB stick, writes the file again.

The optional browser remote service and its checkbox are omitted because its QNX process and scheduler interfaces are unavailable, and with it the SSH and SFTP servers that only it starts, and theirs. The audio resampler uses its scalar path. Networking uses the project's own transports with Mbed TLS's optional net_sockets module disabled. The decoder and CarPlay turn-card code build with FFmpeg. The compatibility declarations under scripts/foundry/include cover a subset of the original NBT ABI for wireless, the loader and the onboard clock. Check network interface layout, io-pkt requests, dispatch, audio timing, menus and recovery on the bench. Passing CI proves compilation and package structure only.

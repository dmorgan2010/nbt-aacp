# Original NBT build on f10/build

Based on test/next at 5901f8ab. Phone navigation and HUD behavior are unchanged. This branch does not publish releases, install anything on a car or depend on Sport HUD.

## Offline tests

Run `bash scripts/test_f10_host.sh` at the repository root on Linux with GCC, G++, GNU timeout and Git. It builds 34 host test programs in a temporary directory. Allow several minutes for the simulated phone sessions. The four-second two-phone setting is specific to the iAP2 host test. The native binary keeps its own timing.

## Actions

Pushes to f10/build run the Linux job when Actions is enabled for the fork. The optional native job requires the repository variable NBT_NATIVE=true and a protected environment called nbt-build. Restrict that environment to the reviewed branch. Manual dispatch requires the workflow on the default branch. Never expose private inputs on a pull request.

For licensed use on Windows runners, prepare a private encrypted 7z archive with QNX650/, qnxconfig/, hmi-libs/ and pem/ at the root. See DEVELOPMENT.md for the Windows toolchain and the original NBT libraries. Only use the project's public Android Auto test identity in pem/. Never include personal keys or vehicle credentials. The job creates an empty password.txt for the upstream presence check and never invokes installation.

Set the environment secrets VM_ARCHIVE_URL (private HTTPS download) and RES_7Z_PASSWORD, plus the environment variable NBT_ARCHIVE_SHA256 (64 hex digits for the encrypted archive). GitHub does not copy upstream secrets into forks. The job checks the archive digest, cross-compiles the QNX x86 programs, runs the installer guard, verifies the manifest and uploads a Python installer artifact. This is a development branch. On a public fork uploaded artifacts may be publicly accessible. Only enable the native job if distribution and your toolchain license allow it.

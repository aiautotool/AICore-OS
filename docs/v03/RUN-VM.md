# AICore OS v0.2 — VM test kit (2026-11-28)
Guest is unchanged from v0.2. This kit adds native binary testing and a portable QEMU integration test. Full VM boot has not been verified in the development environment: no QEMU or /dev/kvm, apt DNS fails, direct binary download unavailable.

## QEMU
Install QEMU on your host (not in the guest). From the extracted directory run `python3 tools/vm_test.py` (Windows: `py -3 tools/vm_test.py`). Set QEMU to the full path of qemu-system-x86_64 if it is not on PATH. Test uses an included disk image and synthetic AQW model fixture, TCG, 64 MiB RAM, no network and no writes to the image. It requires no NumPy for this prebuilt test. Exit 0 only if the expected boot, inference and invalid-input checks all pass.

For interactive use from the same directory:
```
qemu-system-x86_64 -machine pc -accel tcg -cpu max -m 64M -smp 1 -drive file=build/aicore.img,format=raw,if=ide,snapshot=on -device loader,file=build/fixture.ram,addr=0x1000000,force-raw=on -display none -serial stdio -monitor none -no-reboot -nic none
```
Commands: `help`, `gen ai`, `qload 8`, `qrun 4 3 7`, `halt`. QEMU terminal output is serial only; a graphical display alone will not show the AI prompt.

## GitHub Actions
Extract into a private repository root, including `.github/workflows/boot-test.yml`, and push or trigger workflow manually. The job installs QEMU on the host, builds the guest, runs the integration test, and uploads the boot log. This workflow has not been executed here.

## Native binary test (Linux x86-64 development host)
`make native-guest-test` executes kmain from the raw disk image at its original physical/link address, with synthetic E820 memory, model fixture and UART/privileged instruction emulation. It is not a full virtual machine or firmware test. Requires low-address mappings permitted by host (e.g. mmap_min_addr <= 0x4000); do not weaken system protections just for this test. The bundled transcript is from a successful run. Guest itself uses no Linux APIs.

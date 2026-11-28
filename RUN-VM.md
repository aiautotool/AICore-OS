# v0.4 VM
See README.md. `make vm-test` requires QEMU and checks the real BIOS path with 2 virtual CPU workers. `AICORE_VM_CORES=4 make vm-test` tests 4 workers. Neither has passed yet in the build environment because QEMU is missing. `python tools/run_rest.py --cores 4 --memory 1024 --payload build/qwen3.ram --kvm` starts a prepared image.

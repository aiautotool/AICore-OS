CC = gcc
LD = ld
OBJCOPY = objcopy
INCLUDES = -Ikernel/interrupt -Idrivers/firmware -Idrivers/network -Ifs -Inet -Iarch -Ikernel/memory -Ikernel/scheduler -Iai/tensor -Iai/transformer -Iai/tokenizer -Iservices/http
CFLAGS = $(INCLUDES) -std=c11 -O2 -Wall -Wextra -ffreestanding -fno-builtin -fno-stack-protector -fno-pie -fno-pic -m64 -mno-red-zone -mno-avx -msse2 -fno-asynchronous-unwind-tables -fno-unwind-tables
.PHONY: all test run clean train
all: build/aicore.img
build:
	mkdir -p $@
build/boot.o: boot/bios/boot.S | build
	$(CC) -m32 -c $< -o $@
build/boot.bin: build/boot.o
	$(LD) -m elf_i386 -Ttext 0x7c00 --oformat binary -o $@ $<
build/entry.o: arch/x86_64/entry.S | build
	$(CC) -m64 -c $< -o $@
build/kernel.o: kernel/main.c net/tcp.h kernel/interrupt/interrupt.h drivers/firmware/discovery.h fs/vfs.h drivers/network/rtl8139.h kernel/memory/vmm.h kernel/memory/pmm.h kernel/memory/physical.h ai/transformer/model.h ai/transformer/weights.h ai/tensor/q8.h arch/cpu.h ai/transformer/qwen.h ai/transformer/gguf.h ai/transformer/qw_fixture.h services/http/rest.h kernel/scheduler/pool.h arch/smp.h ai/tokenizer/tokenizer.h ai/tokenizer/gguf_tokenizer.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/q8.o: ai/tensor/q8.c ai/tensor/q8.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/gguf.o: ai/transformer/gguf.c ai/transformer/gguf.h ai/tensor/q8.h | build
	$(CC) $(CFLAGS) -Os -ffp-contract=off -c $< -o $@
build/qwen.o: ai/transformer/qwen.c ai/transformer/gguf.h ai/transformer/qwen.h ai/tensor/q8.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/webui_page.h: webui/index.html tools/embed_webui.py | build
	python3 tools/embed_webui.py $< $@
build/rest.o: services/http/rest.c net/tcp.h net/config.h build/webui_page.h kernel/interrupt/interrupt.h drivers/firmware/discovery.h drivers/network/rtl8139.h kernel/memory/vmm.h kernel/memory/pmm.h kernel/memory/physical.h services/http/rest.h | build
	$(CC) $(CFLAGS) -Ibuild -Os -c $< -o $@
build/pool.o: kernel/scheduler/pool.c kernel/scheduler/pool.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/smp.o: arch/x86_64/smp.c arch/smp.h kernel/scheduler/pool.h drivers/firmware/discovery.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/ap.o: arch/x86_64/ap.S | build
	$(CC) -m64 -c $< -o $@
build/tokenizer.o: ai/tokenizer/tokenizer.c ai/tokenizer/tokenizer.h services/http/rest.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/physical.o: kernel/memory/physical.c kernel/memory/physical.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/pmm.o: kernel/memory/pmm.c kernel/memory/pmm.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/vmm.o: kernel/memory/vmm.c kernel/memory/vmm.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/heap.o: kernel/memory/heap.c kernel/memory/vmm.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
PLATFORM_OBJ = build/agent_broker.o build/ai_provider.o build/desktop_agent.o build/graphics_compositor.o build/desktop_shell.o build/desktop_window.o build/graphics_surface.o build/pci_reservation.o build/pci_config.o build/pci_resource.o build/hid_boot.o build/wifi.o build/gop.o build/interrupt.o build/interrupt_asm.o build/discovery.o build/pci.o build/vfs.o build/storage.o build/workspace.o build/ata.o build/virtio_blk.o build/nvme.o build/ethernet.o build/rtl8139.o build/tcp.o build/udp.o build/netconfig.o
BIOS_PLATFORM_OBJ = $(filter-out build/gop.o,$(PLATFORM_OBJ)) build/gop_stub.o
build/ai_provider.o: ai/provider/provider.c ai/provider/provider.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
ai-provider-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iai/provider tests/ai_provider_test.c ai/provider/provider.c -o build/ai-provider-test
	./build/ai-provider-test
build/agent_broker.o: desktop/agent/broker.c desktop/agent/broker.h desktop/agent/agent.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
agent-broker-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Idesktop/agent tests/agent_broker_test.c desktop/agent/broker.c desktop/agent/agent.c -o build/agent-broker-test
	./build/agent-broker-test
build/desktop_agent.o: desktop/agent/agent.c desktop/agent/agent.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
desktop-agent-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Idesktop/agent tests/desktop_agent_test.c desktop/agent/agent.c -o build/desktop-agent-test
	./build/desktop-agent-test
build/desktop_shell.o: desktop/shell/shell.c desktop/shell/shell.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
desktop-shell-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Idesktop/shell tests/desktop_shell_test.c desktop/shell/shell.c -o build/desktop-shell-test
	./build/desktop-shell-test
build/desktop_window.o: desktop/window_manager/window.c desktop/window_manager/window.h desktop/ui/widgets.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
desktop-widgets-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Idesktop/ui tests/desktop_widgets_test.c -o build/desktop-widgets-test
	./build/desktop-widgets-test
desktop-windows-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Idesktop/window_manager tests/desktop_windows_test.c desktop/window_manager/window.c -o build/desktop-windows-test
	./build/desktop-windows-test
build/graphics_compositor.o: graphics/renderer/compositor.c graphics/renderer/compositor.h graphics/renderer/surface.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
graphics-compositor-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Igraphics/renderer tests/graphics_compositor_test.c graphics/renderer/compositor.c graphics/renderer/surface.c -o build/graphics-compositor-test
	./build/graphics-compositor-test
build/graphics_surface.o: graphics/renderer/surface.c graphics/renderer/surface.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
graphics-surface-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Igraphics/renderer tests/graphics_surface_test.c graphics/renderer/surface.c -o build/graphics-surface-test
	./build/graphics-surface-test
build/pci_reservation.o: drivers/pci/reservation.c drivers/pci/reservation.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/pci_config.o: drivers/pci/pci_config.c drivers/firmware/discovery.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/pci_resource.o: drivers/pci/resource.c drivers/pci/resource.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/hid_boot.o: drivers/usb/hid_boot.c drivers/usb/hid_boot.h | build
	$(CC) $(CFLAGS) -Idrivers/usb -Os -c $< -o $@
build/gop_stub.o: drivers/console/gop_stub.c | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/interrupt.o: kernel/interrupt/interrupt.c kernel/interrupt/interrupt.h | build
	$(CC) $(CFLAGS) -mgeneral-regs-only -Os -c $< -o $@
build/interrupt_asm.o: arch/x86_64/interrupt.S | build
	$(CC) -m64 -c $< -o $@
build/discovery.o: drivers/firmware/discovery.c drivers/firmware/discovery.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/pci.o: drivers/pci/pci.c drivers/firmware/discovery.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/storage.o: fs/storage.c fs/storage.h fs/vfs.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/vfs.o: fs/vfs.c fs/vfs.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/nvme.o: drivers/storage/nvme.c fs/storage.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/virtio_blk.o: drivers/storage/virtio_blk.c fs/vfs.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/workspace.o: fs/workspace.c fs/workspace.h fs/vfs.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/ata.o: drivers/storage/ata.c fs/vfs.h fs/workspace.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/ethernet.o: net/ethernet.c net/ethernet.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/rtl8139.o: drivers/network/rtl8139.c net/tcp.h net/config.h drivers/network/rtl8139.h drivers/firmware/discovery.h net/ethernet.h kernel/memory/pmm.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/tcp.o: net/tcp.c net/tcp.h net/ethernet.h services/http/rest.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/udp.o: net/udp.c net/udp.h net/ethernet.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/netconfig.o: net/config.c net/config.h net/udp.h net/ethernet.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/kernel.elf: build/entry.o build/kernel.o build/q8.o build/qwen.o build/gguf.o build/rest.o build/pool.o build/smp.o build/ap.o build/tokenizer.o build/gguf_tokenizer.o build/pmm.o build/physical.o build/vmm.o build/heap.o $(BIOS_PLATFORM_OBJ) arch/x86_64/link.ld
	$(LD) -m elf_x86_64 -T arch/x86_64/link.ld -o $@ build/entry.o build/kernel.o build/q8.o build/qwen.o build/gguf.o build/rest.o build/pool.o build/smp.o build/ap.o build/tokenizer.o build/gguf_tokenizer.o build/pmm.o build/physical.o build/vmm.o build/heap.o $(BIOS_PLATFORM_OBJ)
build/kernel.bin: build/kernel.elf
	$(OBJCOPY) -O binary $< $@
build/aicore.img: build/boot.bin build/kernel.bin
	python3 tools/image.py $^
test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra $(INCLUDES) tests/test.c -o build/test
	./build/test
run: all
	qemu-system-x86_64 -machine pc -cpu qemu64 -m 64M -smp 1 -drive file=build/aicore.img,format=raw,if=ide -display none -serial stdio -monitor none -no-reboot
train:
	python3 tools/train.py
clean:
	rm -rf build

.PHONY: bench
bench: | build
	$(CC) -O3 -std=c11 -Wall -Wextra $(INCLUDES) tools/bench.c ai/tensor/q8.c -o build/bench
	./build/bench
.PHONY: qwen-test
qwen-test: | build
	$(CC) -O2 -ffp-contract=off -DAICORE_TEST_K -std=c11 -Wall -Wextra -fPIC -shared $(INCLUDES) ai/transformer/qwen.c ai/transformer/gguf.c ai/tensor/q8.c tests/test_dispatch.c -o build/libqw.so
	python3 tests/qwen_test.py

.PHONY: host-runner
host-runner: | build
	$(CC) -O3 -Wall -Wextra $(INCLUDES) tools/runner.c ai/transformer/qwen.c ai/transformer/gguf.c ai/tensor/q8.c kernel/scheduler/pool.c -pthread -o build/qwen-run
.PHONY: vm-test
vm-test: all
	$(MAKE) qwen-test
	$(MAKE) all
	python3 tests/vm_test.py

.PHONY: native-guest-test
native-guest-test: all
	python3 tools/ram_payload.py build/fixture.aqw build/fixture.ram
	$(CC) -O2 -Wall -Wextra tests/native_guest_test.c -o build/native_guest_test
	./build/native_guest_test $$(nm build/kernel.elf | awk '$$3=="kmain"{print $$1}') $$(nm build/kernel.elf | awk '$$3=="__bss_start"{print $$1}')

.PHONY: rest-test run-rest
rest-test: all
	python3 tools/ram_payload.py build/fixture.aqw build/fixture.ram
	$(CC) -O2 -Wall -Wextra tests/native_rest_test.c -o build/native_rest_test
	python3 tests/rest_test.py
run-rest: all
	qemu-system-x86_64 -machine pc -cpu max -m 64M -smp 1 -drive file=build/aicore.img,format=raw,if=ide,snapshot=on -display none -serial stdio -chardev socket,id=api,host=127.0.0.1,port=8080,server=on,wait=off -serial chardev:api -monitor none -no-reboot -nic none

.PHONY: gguf-q4k-bench
gguf-q4k-bench: | build
	$(CC) -O2 -ffp-contract=off -Wall -Wextra $(INCLUDES) tools/gguf_q4k_bench.c ai/transformer/gguf.c ai/tensor/q8.c -o build/gguf-q4k-bench
	./build/gguf-q4k-bench

.PHONY: gguf-group-bench
gguf-group-bench: | build
	$(CC) -O2 -ffp-contract=off -Wall -Wextra $(INCLUDES) -Itools tools/gguf_group_bench.c ai/transformer/gguf.c ai/tensor/q8.c kernel/scheduler/pool.c -pthread -o build/gguf-group-bench
	./build/gguf-group-bench 1
	./build/gguf-group-bench 2
	./build/gguf-group-bench 4

.PHONY: smp-bench
smp-bench: | build
	$(CC) -O3 -Wall -Wextra $(INCLUDES) tools/smp_bench.c kernel/scheduler/pool.c ai/tensor/q8.c -pthread -o build/smp-bench
	./build/smp-bench 1
	./build/smp-bench 2
	./build/smp-bench 4

.PHONY: chat-test
chat-test: all
	$(CC) -O2 -Wall -Wextra tests/native_rest_test.c -o build/native_rest_test
	python3 tests/chat_test.py

.PHONY: pmm-test
pmm-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Ikernel/memory kernel/memory/pmm.c tests/pmm_test.c -o build/pmm-test
	./build/pmm-test

.PHONY: vmm-test
vmm-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Ikernel/memory kernel/memory/pmm.c kernel/memory/vmm.c tests/vmm_test.c -o build/vmm-test
	./build/vmm-test

.PHONY: platform-test uefi
platform-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra $(INCLUDES) tests/platform_test.c drivers/firmware/discovery.c fs/vfs.c net/ethernet.c -o build/platform-test
	./build/platform-test

.PHONY: platform-linux-test linux-target platform-native-compile dual-platform-test task-engine-test agent-engine-test tool-router-test
platform-linux-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iplatform tests/platform_abstraction_test.c platform/linux.c -o build/platform-linux-test
	./build/platform-linux-test

linux-target: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iplatform platform/linux_main.c platform/linux.c -o build/aicore-linux
	./build/aicore-linux

platform-native-compile: | build
	$(NATIVE_CC) $(NATIVE_CFLAGS) -Iplatform -c platform/native.c -o build/platform-native.o

dual-platform-test: platform-linux-test platform-native-compile
	@echo "PASS dual platform targets (Linux runtime + Native freestanding adapter)"

task-engine-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Idesktop/agent tests/task_engine_test.c desktop/agent/task_engine.c -o build/task-engine-test
	./build/task-engine-test

agent-engine-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Idesktop/agent tests/agent_engine_integration_test.c desktop/agent/engine.c desktop/agent/tool_registry.c -o build/agent-engine-test
	./build/agent-engine-test

tool-router-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Idesktop/agent -Iai/provider tests/tool_router_test.c desktop/agent/tool_registry.c ai/provider/router.c ai/provider/provider.c -o build/tool-router-test
	./build/tool-router-test

NATIVE_CC ?= $(CC)
NATIVE_CFLAGS ?= -ffreestanding -m64 -mno-red-zone
ifeq ($(shell uname -m),arm64)
NATIVE_CC := clang
NATIVE_CFLAGS := --target=x86_64-unknown-elf -ffreestanding -m64 -mno-red-zone
endif
uefi: build/uefi/kernel.elf
	$(MAKE) -C boot/uefi

.PHONY: net-test
net-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra $(INCLUDES) net/ethernet.c net/tcp.c net/udp.c tests/tcp_test.c -o build/net-test
	./build/net-test
	$(CC) -std=c11 -O2 -Wall -Wextra $(INCLUDES) net/ethernet.c net/udp.c net/config.c tests/net_config_test.c -o build/net-config-test
	./build/net-config-test

.PHONY: physical-test
physical-test: | build
	$(CC) -O2 -std=c11 -Wall -Wextra $(INCLUDES) tests/physical_test.c kernel/memory/physical.c kernel/memory/pmm.c drivers/firmware/discovery.c -o build/physical-test
	./build/physical-test

.PHONY: workspace-test
workspace-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra $(INCLUDES) tests/workspace_test.c fs/workspace.c desktop/agent/agent.c -o build/workspace-test
	./build/workspace-test
.PHONY: storage-test
storage-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra $(INCLUDES) tests/storage_test.c fs/storage.c -o build/storage-test
	python3 -c 'from pathlib import Path; Path("build/storage-payload").write_bytes(bytes(i%251 for i in range(1536))); Path("build/storage-test.img").unlink(missing_ok=True)'
	python3 tools/fat_model_disk.py build/storage-payload build/storage-test.img
	./build/storage-test build/storage-test.img
	python3 tests/storage_image_test.py

.PHONY: gguf-test
gguf-test: qwen-test
	python3 tests/gguf_test.py

build/unicode_ranges.h: tools/unicode_ranges.py | build
	python3 $< $@
build/gguf_tokenizer.o: ai/tokenizer/gguf_tokenizer.c ai/tokenizer/gguf_tokenizer.h build/unicode_ranges.h | build
	$(CC) $(CFLAGS) -Ibuild -Os -c $< -o $@

.PHONY: gguf-chat-test
gguf-chat-test: build/unicode_ranges.h
	python3 tests/gguf_chat_fixture.py
	$(CC) -std=c11 -O2 -Wall -Wextra $(INCLUDES) -Ibuild ai/tokenizer/gguf_tokenizer.c ai/tokenizer/tokenizer.c kernel/memory/pmm.c tests/gguf_tokenizer_test.c -o build/gguf-tokenizer-test
	./build/gguf-tokenizer-test

# UEFI kernel has independent entry and link address; BIOS image unchanged.
build/uefi_entry.o: arch/x86_64/uefi_entry.S | build
	$(CC) -m64 -c $< -o $@
build/uefi/kernel.elf: build/uefi_entry.o build/kernel.o build/q8.o build/qwen.o build/gguf.o build/rest.o build/pool.o build/smp.o build/ap.o build/tokenizer.o build/gguf_tokenizer.o build/pmm.o build/physical.o build/vmm.o build/heap.o $(PLATFORM_OBJ) arch/x86_64/uefi_link.ld
	mkdir -p build/uefi
	$(LD) -m elf_x86_64 -T arch/x86_64/uefi_link.ld -o $@ build/uefi_entry.o build/kernel.o build/q8.o build/qwen.o build/gguf.o build/rest.o build/pool.o build/smp.o build/ap.o build/tokenizer.o build/gguf_tokenizer.o build/pmm.o build/physical.o build/vmm.o build/heap.o $(PLATFORM_OBJ)
.PHONY: usb-image usb-image-with-model default-model usb-image-empty
DEFAULT_MODEL := models/Qwen_Qwen3-0.6B-Q4_K_M.gguf
USB_IMAGE ?= build/aicore-uefi.img
default-model:
	python3 tools/default_model.py
# Default boot media is self-contained and works offline without model weights.
# MODEL remains an explicit opt-in for a locally supplied file.
usb-image: uefi
	python3 tools/uefi_usb.py --efi build/uefi/BOOTX64.EFI --kernel build/uefi/kernel.elf --output "$(USB_IMAGE)" $(if $(MODEL),--model "$(MODEL)",)
usb-image-empty: uefi
	python3 tools/uefi_usb.py --efi build/uefi/BOOTX64.EFI --kernel build/uefi/kernel.elf --output "$(USB_IMAGE)"
usb-image-with-model: uefi
	$(if $(MODEL),:,python3 tools/default_model.py)
	python3 tools/uefi_usb.py --efi build/uefi/BOOTX64.EFI --kernel build/uefi/kernel.elf --output "$(USB_IMAGE)" --model "$(if $(MODEL),$(MODEL),$(DEFAULT_MODEL))"

FONT_PYTHON ?= python3
build/inter_vietnamese.h: tools/vietnamese_font.py assets/fonts/Inter.ttf | build
	$(FONT_PYTHON) tools/vietnamese_font.py assets/fonts/Inter.ttf $@
.PHONY: uefi-catalog-test
uefi-catalog-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Ikernel/memory tests/uefi_catalog_test.c -o build/uefi-catalog-test
	./build/uefi-catalog-test
.PHONY: desktop-font-test
desktop-font-test: build/inter_vietnamese.h
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Idrivers/console -Ibuild tests/desktop_font_test.c -o build/desktop-font-test
	./build/desktop-font-test
build/gop.o: drivers/console/gop.c fs/workspace.h desktop/files/writable.h desktop/files/text_edit.h desktop/files/browser.h fs/storage.h kernel/memory/uefi_catalog.h drivers/console/text_font.h build/inter_vietnamese.h ai/provider/provider.h desktop/agent/broker.h desktop/agent/agent.h desktop/shell/shell.h desktop/theme/theme.h desktop/ui/widgets.h desktop/window_manager/window.h graphics/renderer/surface.h graphics/renderer/compositor.h drivers/firmware/discovery.h drivers/console/inter_font.h drivers/console/wallpaper.h net/wifi/wifi.h kernel/memory/uefi_boot.h | build
	$(CC) $(CFLAGS) -Inet/wifi -Ibuild -Os -c $< -o $@

build/kernel.o build/rest.o build/physical.o build/heap.o build/pci.o build/interrupt.o build/smp.o: kernel/memory/uefi_boot.h

build/wifi.o: net/wifi/wifi.c net/wifi/wifi.h | build
	$(CC) $(CFLAGS) -Inet/wifi -Os -c $< -o $@
.PHONY: wifi-test
wifi-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Inet/wifi net/wifi/wifi.c tests/wifi_test.c -o build/wifi-test
	./build/wifi-test

.PHONY: gguf-smp-test
gguf-smp-test: | build
	$(CC) -O2 -ffp-contract=off -Wall -Wextra $(INCLUDES) -Itools tests/gguf_smp_test.c ai/transformer/gguf.c ai/tensor/q8.c kernel/scheduler/pool.c -pthread -o build/gguf-smp-test
	./build/gguf-smp-test 1
	./build/gguf-smp-test 2
	./build/gguf-smp-test 4

.PHONY: usb-hid-test
usb-hid-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Idrivers/usb tests/usb_hid_boot_test.c drivers/usb/hid_boot.c -o build/usb-hid-test
	./build/usb-hid-test

.PHONY: pci-resource-test
pci-resource-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Idrivers/pci tests/pci_resource_test.c drivers/pci/resource.c -o build/pci-resource-test
	./build/pci-resource-test

.PHONY: pci-config-test
pci-config-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -pthread -DAICORE_PCI_CONFIG_TEST -Idrivers/firmware tests/pci_config_test.c drivers/pci/pci_config.c -o build/pci-config-test
	./build/pci-config-test

.PHONY: pci-reservation-test
pci-reservation-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -pthread -Idrivers/pci tests/pci_reservation_test.c drivers/pci/reservation.c -o build/pci-reservation-test
	./build/pci-reservation-test

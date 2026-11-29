CLANG ?= clang
LINK ?= lld-link
ROOT := ../..
OUT := $(ROOT)/build/uefi
.PHONY: all
all: $(OUT)/BOOTX64.EFI
$(OUT):
	mkdir -p $@
$(OUT)/probe.obj: probe.c | $(OUT)
	$(CLANG) --target=x86_64-pc-windows-msvc -ffreestanding -fshort-wchar -fno-stack-protector -fno-builtin -Os -Wall -Wextra -c $< -o $@
$(OUT)/BOOTX64.EFI: $(OUT)/probe.obj
	$(LINK) /subsystem:efi_application /entry:efi_main /nodefaultlib /out:$@ $<

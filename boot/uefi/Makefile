CLANG ?= clang
LINK ?= lld-link
ROOT := ../..
OUT := $(ROOT)/build/uefi
.PHONY: all
all: $(OUT)/BOOTX64.EFI
$(OUT):
	mkdir -p $@
$(OUT)/loader.obj: loader.c $(ROOT)/kernel/memory/uefi_boot.h $(ROOT)/kernel/memory/uefi_catalog.h | $(OUT)
	$(CLANG) --target=x86_64-pc-windows-msvc -ffreestanding -fshort-wchar -fno-stack-protector -fno-builtin -Os -Wall -Wextra -mno-red-zone -c $< -o $@
$(OUT)/BOOTX64.EFI: $(OUT)/loader.obj
	$(LINK) /subsystem:efi_application /entry:efi_main /nodefaultlib /out:$@ $<

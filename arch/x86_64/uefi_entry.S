.section .entry,"ax"
.code64
.global uefi_start
uefi_start:
    cli
    cld
    lea uefi_stack_top(%rip),%rsp
    xor %ebp,%ebp
    mov %rdi,uefi_boot(%rip)
    mov %cr4,%rax
    and $-129,%rax
    mov %rax,%cr4 # flush any firmware global translations
    mov 8(%rdi),%rax
    mov %rax,%cr3
    lgdt uefi_gdtr(%rip)
    pushq $0x18
    lea 1f(%rip),%rax
    pushq %rax
    lretq
1:  mov $0x10,%ax
    mov %ax,%ds
    mov %ax,%es
    mov %ax,%ss
    xor %eax,%eax
    mov %ax,%fs
    mov %ax,%gs
    mov %cr0,%rax
    and $-13,%rax
    or $2,%rax
    mov %rax,%cr0
    mov %cr4,%rax
    or $0x600,%rax
    mov %rax,%cr4
    fninit
    ldmxcsr uefi_mxcsr(%rip)
    call kmain
2:  cli
    hlt
    jmp 2b
.align 8
uefi_gdt: .quad 0,0x00cf9a000000ffff,0x00cf92000000ffff,0x00af9a000000ffff
uefi_gdtr: .word 31
    .quad uefi_gdt
uefi_mxcsr: .long 0x1f80
.section .bss,"aw",@nobits
.align 16
 .global uefi_idt_storage
.align 4096
uefi_idt_storage: .skip 4096
.align 16
uefi_stack: .skip 65536
uefi_stack_top:
.section .note.GNU-stack,"",@progbits

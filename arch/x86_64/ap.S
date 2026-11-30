/* Position-independent trampoline copied to physical 0x8000. */
.section .text
.code16
.global ap_start,ap_end,ap_cr3,ap_stack
ap_start:
    cli
    cld
    mov %cs,%ax
    mov %ax,%ds
    lgdt (ap_gdtr-ap_start)
    mov %cr0,%eax
    or $1,%eax
    mov %eax,%cr0
    ljmpl $0x08,$(0x8000+ap_pm-ap_start)
.code32
ap_pm:
    mov $0x10,%ax
    mov %ax,%ds
    mov %ax,%es
    mov %ax,%ss
    mov %ax,%fs
    mov %ax,%gs
    mov %cr4,%eax
    or $0x620,%eax
    mov %eax,%cr4
    mov (0x8000+ap_cr3-ap_start),%eax
    mov %eax,%cr3
    mov $0xc0000080,%ecx
    rdmsr
    or $0x100,%eax
    wrmsr
    mov %cr0,%eax
    and $0xfffffff3,%eax
    or $0x80000002,%eax
    mov %eax,%cr0
    ljmp $0x18,$(0x8000+ap_lm-ap_start)
.code64
ap_lm:
    mov $0x10,%ax
    mov %ax,%ds
    mov %ax,%es
    mov %ax,%ss
    xor %eax,%eax
    mov %ax,%fs
    mov %ax,%gs
    mov $1,%eax
    movabs $ap_index,%rdx
    lock xaddl %eax,(%rdx)
    cmp $32,%eax
    jae ap_halt
    mov %eax,%edi
    inc %eax
    shl $16,%eax
    mov (0x8000+ap_stack-ap_start),%edx
    add %edx,%eax
    mov %rax,%rsp
    xor %ebp,%ebp
    fninit
    pushq $0x1f80
    ldmxcsr (%rsp)
    add $8,%rsp
    movabs $ap_main,%rax
    call *%rax
ap_halt:
    cli
    hlt
    jmp ap_halt
.align 4
ap_cr3: .long 0x1000
ap_stack: .long 0x200000
.align 8
ap_gdt:
    .quad 0,0x00cf9a000000ffff,0x00cf92000000ffff,0x00af9a000000ffff
ap_gdtr:
    .word 31
    .long 0x8000+ap_gdt-ap_start
ap_end:
.section .note.GNU-stack,"",@progbits

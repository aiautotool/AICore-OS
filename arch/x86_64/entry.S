.section .entry,"ax"
.code16
.global stage2_start
stage2_start:
    cli
    cld
    mov %cs,%ax
    mov %ax,%ds
    # BIOS E820 physical RAM map at 0:5000; count at 0:4ff0.
    xor %ax,%ax
    mov %ax,%es
    movw $0,%es:0x4ff0
    mov $0x5000,%di
    xorl %ebx,%ebx
    sti
.e820_next:
    movl $1,%es:20(%di)
    movl $0xe820,%eax
    movl $0x534d4150,%edx
    movl $24,%ecx
    int $0x15
    jc .e820_end
    cmpl $0x534d4150,%eax
    jne .e820_bad
    cmpl $20,%ecx
    jb .e820_bad
    incw %es:0x4ff0
    add $24,%di
    testl %ebx,%ebx
    jz .e820_end
    cmpw $64,%es:0x4ff0
    jb .e820_next
.e820_bad:
    movw $0,%es:0x4ff0
.e820_end:
    cli
    mov %cs,%ax
    mov %ax,%ds
    in $0x92,%al
    or $2,%al
    and $0xfe,%al
    out %al,$0x92
    lgdt (gdtr-stage2_start)
    mov %cr0,%eax
    or $1,%eax
    mov %eax,%cr0
    ljmpl $0x08,$protected
.code32
protected:
    mov $0x10,%ax
    mov %ax,%ds
    mov %ax,%es
    mov %ax,%ss
    mov %ax,%fs
    mov %ax,%gs
    mov $0x90000,%esp
    xor %eax,%eax
    mov $0x1000,%edi
    mov $3072,%ecx
    rep stosl
    movl $0x2003,0x1000
    movl $0x3003,0x2000
    # identity map LAPIC 2 MiB page at 0xfee00000, uncached.
    xor %eax,%eax
    mov $0x6000,%edi
    mov $1024,%ecx
    rep stosl
    movl $0x6003,0x2018
    movl $0xfee0009b,0x6fb8
    mov $0x3000,%edi
    mov $0x83,%eax
    mov $512,%ecx
1:  mov %eax,(%edi)
    add $0x200000,%eax
    add $8,%edi
    loop 1b
    mov %cr4,%eax
    or $0x620,%eax
    mov %eax,%cr4
    mov $0x1000,%eax
    mov %eax,%cr3
    # Enable NX only if supported. Heap aliases can then be non-executable.
    mov $0x80000000,%eax
    cpuid
    cmp $0x80000001,%eax
    jb 5f
    mov $0x80000001,%eax
    cpuid
    and $0x100000,%edx
    shr $9,%edx
    mov %edx,%esi
    jmp 6f
5:  xor %esi,%esi
6:  mov $0xc0000080,%ecx
    rdmsr
    or %esi,%eax
    or $0x100,%eax
    wrmsr
    mov %cr0,%eax
    and $0xfffffff3,%eax
    or $0x80000002,%eax
    mov %eax,%cr0
    ljmp $0x18,$long_mode
.code64
long_mode:
    mov $0x10,%ax
    mov %ax,%ds
    mov %ax,%es
    mov %ax,%ss
    xor %eax,%eax
    mov %ax,%fs
    mov %ax,%gs
    mov $0x90000,%rsp
    xor %ebp,%ebp
    cld
    lea __bss_start(%rip),%rdi
    lea __bss_end(%rip),%rcx
    sub %rdi,%rcx
    xor %eax,%eax
    rep stosb
    fninit
    ldmxcsr mxcsr_default(%rip)
    call kmain
2:  cli
    hlt
    jmp 2b
.align 4
mxcsr_default: .long 0x1f80
.align 8
gdt:
    .quad 0
    .quad 0x00cf9a000000ffff
    .quad 0x00cf92000000ffff
    .quad 0x00af9a000000ffff
gdt_end:
gdtr:
    .word gdt_end-gdt-1
    .long gdt
.section .note.GNU-stack,"",@progbits

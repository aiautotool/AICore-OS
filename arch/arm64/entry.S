/* ELF direct boot for QEMU virt, nonsecure EL1; also handles EL2 entry. */
.section .text.boot,"ax"
.global _start, arm_ap_entry
_start:
    mov x20,x0
    msr daifset,#15
    mrs x9,CurrentEL
    cmp x9,#8
    b.ne 1f
    mov x9,#(1 << 31)
    msr hcr_el2,x9
    msr cptr_el2,xzr
    mov x9,#3
    msr cnthctl_el2,x9
    msr cntvoff_el2,xzr
    adr x9,1f
    msr elr_el2,x9
    mov x9,#0x3c5
    msr spsr_el2,x9
    eret
1:  msr spsel,#1
    ldr x9,=__stack_top
    mov sp,x9
    ldr x9,=__bss_start
    ldr x10,=__bss_end
2:  cmp x9,x10
    b.hs 3f
    str xzr,[x9],#8
    b 2b
3:  ldr x9,=arm_fdt_pointer
    str x20,[x9]
    ldr x9,=arm_l1
    mov x10,#0x601 /* device, AF, XN via high bits below */
    orr x10,x10,#(3 << 53)
    str x10,[x9]
    mov x10,#0x705 /* normal WB, inner shareable, AF */
    orr x10,x10,#0x40000000
    str x10,[x9,#8]
    dsb sy
    bl arm_mmu
    bl kmain
4:  wfe
    b 4b
/* PSCI CPU_ON supplies logical worker index in x0. */
arm_ap_entry:
    msr daifset,#15
    msr spsel,#1
    cmp x0,#1
    b.lo 4b
    cmp x0,#8
    b.hi 4b
    ldr x9,=__ap_stacks
    add x9,x9,x0,lsl #17
    mov sp,x9
    mov x19,x0
    bl arm_mmu
    mov x0,x19
    bl arm_ap_main
    b 4b
arm_mmu:
    mov x9,#(3 << 20)
    msr cpacr_el1,x9
    isb
    msr fpcr,xzr
    msr fpsr,xzr
    mov x9,#0xff00
    msr mair_el1,x9
    /* 39-bit VA, 4K granule, WBWA, shareable; derive IPS from CPU. */
    mrs x10,id_aa64mmfr0_el1
    and x10,x10,#15
    cmp x10,#5
    mov x11,#5
    csel x10,x10,x11,ls
    ldr x9,=0x803519
    orr x9,x9,x10,lsl #32
    msr tcr_el1,x9
    ldr x9,=arm_l1
    msr ttbr0_el1,x9
    msr ttbr1_el1,xzr
    ldr x9,=arm_vectors
    msr vbar_el1,x9
    dsb sy
    isb
    tlbi vmalle1
    dsb sy
    isb
    ldr x9,=0x30d01805
    msr sctlr_el1,x9
    isb
    ret
.balign 2048
arm_vectors:
    stp x0,x1,[sp,#-16]! 
    mov x0,#0
    b arm_vector_common
    .space 116
    stp x0,x1,[sp,#-16]! 
    mov x0,#1
    b arm_vector_common
    .space 116
    stp x0,x1,[sp,#-16]! 
    mov x0,#2
    b arm_vector_common
    .space 116
    stp x0,x1,[sp,#-16]! 
    mov x0,#3
    b arm_vector_common
    .space 116
    stp x0,x1,[sp,#-16]! 
    mov x0,#4
    b arm_vector_common
    .space 116
    stp x0,x1,[sp,#-16]! 
    mov x0,#5
    b arm_vector_common
    .space 116
    stp x0,x1,[sp,#-16]! 
    mov x0,#6
    b arm_vector_common
    .space 116
    stp x0,x1,[sp,#-16]! 
    mov x0,#7
    b arm_vector_common
    .space 116
    stp x0,x1,[sp,#-16]! 
    mov x0,#8
    b arm_vector_common
    .space 116
    stp x0,x1,[sp,#-16]! 
    mov x0,#9
    b arm_vector_common
    .space 116
    stp x0,x1,[sp,#-16]! 
    mov x0,#10
    b arm_vector_common
    .space 116
    stp x0,x1,[sp,#-16]! 
    mov x0,#11
    b arm_vector_common
    .space 116
    stp x0,x1,[sp,#-16]! 
    mov x0,#12
    b arm_vector_common
    .space 116
    stp x0,x1,[sp,#-16]! 
    mov x0,#13
    b arm_vector_common
    .space 116
    stp x0,x1,[sp,#-16]! 
    mov x0,#14
    b arm_vector_common
    .space 116
    stp x0,x1,[sp,#-16]! 
    mov x0,#15
    b arm_vector_common
    .space 116
arm_vector_common:
    sub sp,sp,#160
    stp x2,x3,[sp,#0]
    stp x4,x5,[sp,#16]
    stp x6,x7,[sp,#32]
    stp x8,x9,[sp,#48]
    stp x10,x11,[sp,#64]
    stp x12,x13,[sp,#80]
    stp x14,x15,[sp,#96]
    stp x16,x17,[sp,#112]
    stp x18,x19,[sp,#128]
    str x30,[sp,#144]
    mrs x1,esr_el1
    mrs x2,elr_el1
    str x2,[sp,#152]
    add x2,sp,#152
    mrs x3,far_el1
    bl arm_exception
    ldr x2,[sp,#152]
    msr elr_el1,x2
    ldr x30,[sp,#144]
    ldp x2,x3,[sp,#0]
    ldp x4,x5,[sp,#16]
    ldp x6,x7,[sp,#32]
    ldp x8,x9,[sp,#48]
    ldp x10,x11,[sp,#64]
    ldp x12,x13,[sp,#80]
    ldp x14,x15,[sp,#96]
    ldp x16,x17,[sp,#112]
    ldp x18,x19,[sp,#128]
    add sp,sp,#160
    ldp x0,x1,[sp],#16
    eret
.section .bss,"aw",%nobits
.balign 4096
.global arm_l1
arm_l1: .skip 4096

.balign 8
.global arm_fdt_pointer
arm_fdt_pointer: .skip 8

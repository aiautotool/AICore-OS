/* ELF direct boot for QEMU virt, nonsecure EL1; also handles EL2 entry. */
.section .text.boot,"ax"
.global _start, arm_ap_entry
_start:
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
3:  ldr x9,=arm_l1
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
    /* T0SZ=32, 4K granule, inner WBWA, inner shareable, TTBR1 disabled. */
    ldr x9,=0x803520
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
.rept 16
    b 4b
    .space 124
.endr
.section .bss,"aw",%nobits
.balign 4096
.global arm_l1
arm_l1: .skip 4096

.code16
.section .text
.global _start
_start:
    ljmp $0, $entry
entry:
    cld
    cli
    xor %ax,%ax
    mov %ax,%ds
    mov %ax,%es
    mov %ax,%ss
    mov $0x7c00,%sp
    sti
    mov %dl, drive
    mov $0x41,%ah
    mov $0x55aa,%bx
    int $0x13
    jc fail
    cmp $0xaa55,%bx
    jne fail
    test $1,%cx
    jz fail
    mov drive,%dl
    mov $dap,%si
    mov $0x42,%ah
    int $0x13
    jc fail
    ljmp $0x1000,$0
fail:
    mov $msg,%si
1:  lodsb
    test %al,%al
    jz 2f
    mov $0x0e,%ah
    mov $0x0007,%bx
    int $0x10
    jmp 1b
2:  cli
    hlt
    jmp 2b
.align 4
dap:
    .byte 16,0
    .word 120,0,0x1000
    .quad 1
drive: .byte 0
msg: .asciz "AICore: boot disk read failed"
.org 510
.word 0xaa55

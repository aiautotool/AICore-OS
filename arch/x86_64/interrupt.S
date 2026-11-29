.text
.code64
isr0:
    pushq $0
    pushq $0
    jmp common_isr
isr1:
    pushq $0
    pushq $1
    jmp common_isr
isr2:
    pushq $0
    pushq $2
    jmp common_isr
isr3:
    pushq $0
    pushq $3
    jmp common_isr
isr4:
    pushq $0
    pushq $4
    jmp common_isr
isr5:
    pushq $0
    pushq $5
    jmp common_isr
isr6:
    pushq $0
    pushq $6
    jmp common_isr
isr7:
    pushq $0
    pushq $7
    jmp common_isr
isr8:
    pushq $8
    jmp common_isr
isr9:
    pushq $0
    pushq $9
    jmp common_isr
isr10:
    pushq $10
    jmp common_isr
isr11:
    pushq $11
    jmp common_isr
isr12:
    pushq $12
    jmp common_isr
isr13:
    pushq $13
    jmp common_isr
isr14:
    pushq $14
    jmp common_isr
isr15:
    pushq $0
    pushq $15
    jmp common_isr
isr16:
    pushq $0
    pushq $16
    jmp common_isr
isr17:
    pushq $17
    jmp common_isr
isr18:
    pushq $0
    pushq $18
    jmp common_isr
isr19:
    pushq $0
    pushq $19
    jmp common_isr
isr20:
    pushq $0
    pushq $20
    jmp common_isr
isr21:
    pushq $21
    jmp common_isr
isr22:
    pushq $0
    pushq $22
    jmp common_isr
isr23:
    pushq $0
    pushq $23
    jmp common_isr
isr24:
    pushq $0
    pushq $24
    jmp common_isr
isr25:
    pushq $0
    pushq $25
    jmp common_isr
isr26:
    pushq $0
    pushq $26
    jmp common_isr
isr27:
    pushq $0
    pushq $27
    jmp common_isr
isr28:
    pushq $0
    pushq $28
    jmp common_isr
isr29:
    pushq $29
    jmp common_isr
isr30:
    pushq $30
    jmp common_isr
isr31:
    pushq $0
    pushq $31
    jmp common_isr
isr32:
    pushq $0
    pushq $32
    jmp common_isr
isr254:
    pushq $0
    pushq $254
    jmp common_isr
isr255:
    pushq $0
    pushq $255
    jmp common_isr
common_isr:
    cld
    push %rax
    push %rcx
    push %rdx
    push %rbx
    push %rbp
    push %rsi
    push %rdi
    push %r8
    push %r9
    push %r10
    push %r11
    push %r12
    push %r13
    push %r14
    push %r15
    lea 120(%rsp),%rdi
    mov %rsp,%r12
    and $-16,%rsp
    call x86_exception
    mov %r12,%rsp
    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rdi
    pop %rsi
    pop %rbp
    pop %rbx
    pop %rdx
    pop %rcx
    pop %rax
    add $16,%rsp
    iretq
.section .rodata
.global x86_vectors
x86_vectors:
    .quad isr0
    .quad isr1
    .quad isr2
    .quad isr3
    .quad isr4
    .quad isr5
    .quad isr6
    .quad isr7
    .quad isr8
    .quad isr9
    .quad isr10
    .quad isr11
    .quad isr12
    .quad isr13
    .quad isr14
    .quad isr15
    .quad isr16
    .quad isr17
    .quad isr18
    .quad isr19
    .quad isr20
    .quad isr21
    .quad isr22
    .quad isr23
    .quad isr24
    .quad isr25
    .quad isr26
    .quad isr27
    .quad isr28
    .quad isr29
    .quad isr30
    .quad isr31
    .quad isr32
    .quad isr254
    .quad isr255
.section .note.GNU-stack,"",@progbits

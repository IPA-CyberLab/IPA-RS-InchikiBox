# Arguments use the Windows x64 ABI. Restore the caller's nonvolatile
# registers and return with the direction flag clear.
.text
.globl copy64
copy64:
    pushq %rsi
    pushq %rdi
    movq %rcx, %rdi
    movq %rdx, %rsi
    movl $64, %ecx
    rep movsb
    popq %rdi
    popq %rsi
    ret
.globl backward64
backward64:
    pushq %rsi
    pushq %rdi
    leaq 63(%rcx), %rdi
    leaq 63(%rdx), %rsi
    movl $64, %ecx
    std
    rep movsb
    cld
    popq %rdi
    popq %rsi
    ret
.globl split32
split32:
    pushq %rsi
    pushq %rdi
    movq %rcx, %rdi
    movq %rdx, %rsi
    movl $16, %ecx
1:
    lodsb
    stosb
    incq %rsi
    decl %ecx
    jnz 1b
    leaq 1(%rdx), %rsi
    movl $16, %ecx
2:
    lodsb
    stosb
    incq %rsi
    decl %ecx
    jnz 2b
    popq %rdi
    popq %rsi
    ret

# Number of unexamined bytes, with bit 8 indicating equality on the last byte.
.globl compare64
compare64:
    pushq %rsi
    pushq %rdi
    movq %rcx, %rsi
    movq %rdx, %rdi
    movl $64, %ecx
    xorl %eax, %eax
    repe cmpsb
    sete %al
    shll $8, %eax
    orl %ecx, %eax
    popq %rdi
    popq %rsi
    ret
.globl find64
find64:
    pushq %rdi
    movq %rcx, %rdi
    movl %edx, %eax
    movl $64, %ecx
    repne scasb
    sete %al
    movzbl %al, %eax
    shll $8, %eax
    orl %ecx, %eax
    popq %rdi
    ret

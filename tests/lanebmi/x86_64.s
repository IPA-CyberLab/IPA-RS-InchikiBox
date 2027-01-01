.text
.globl transform
.seh_proc transform
transform:
    pushq %rbx
    .seh_pushreg %rbx
    .seh_endprologue
    movq %rcx, %r10
    movq %rdx, %r11
    movl $7, %eax
    xorl %ecx, %ecx
    cpuid
    andl $0x108, %ebx
    cmpl $0x108, %ebx
    jne missing

    .macro lane suffix, offset, start, x, y, tmp, lo
    mov\suffix \offset(%r10), \x
    mov\suffix (16+\offset)(%r10), \y
    andn\suffix \x, \y, \tmp
    mov\suffix \tmp, (16*(\start+0)+\offset)(%r11)
    bextr\suffix \y, \x, \tmp
    mov\suffix \tmp, (16*(\start+1)+\offset)(%r11)
    bzhi\suffix \y, \x, \tmp
    mov\suffix \tmp, (16*(\start+2)+\offset)(%r11)
    pdep\suffix \offset(%r10), \y, \tmp
    mov\suffix \tmp, (16*(\start+3)+\offset)(%r11)
    pext\suffix \x, \y, \tmp
    mov\suffix \tmp, (16*(\start+4)+\offset)(%r11)
    rorx\suffix $13, \offset(%r10), \tmp
    mov\suffix \tmp, (16*(\start+5)+\offset)(%r11)
    shlx\suffix \y, \x, \tmp
    mov\suffix \tmp, (16*(\start+6)+\offset)(%r11)
    shrx\suffix \y, \x, \tmp
    mov\suffix \tmp, (16*(\start+7)+\offset)(%r11)
    sarx\suffix \y, \x, \tmp
    mov\suffix \tmp, (16*(\start+8)+\offset)(%r11)
    mulx\suffix \x, \lo, \tmp
    mov\suffix \lo, (16*(\start+9)+\offset)(%r11)
    mov\suffix \tmp, (16*(\start+10)+\offset)(%r11)
    .endm
    lane q, 0, 0, %r9, %rdx, %r8, %rax
    lane q, 8, 0, %r9, %rdx, %r8, %rax
    lane l, 0, 11, %r9d, %edx, %r8d, %eax
    lane l, 4, 11, %r9d, %edx, %r8d, %eax
    lane l, 8, 11, %r9d, %edx, %r8d, %eax
    lane l, 12, 11, %r9d, %edx, %r8d, %eax
    blsil (%r10), %eax
    movl %eax, 352(%r11)
    blsrl 4(%r10), %eax
    movl %eax, 356(%r11)
    blsmskl 8(%r10), %eax
    movl %eax, 360(%r11)
    tzcntl 12(%r10), %eax
    movl %eax, 364(%r11)
    popq %rbx
    retq
missing:
    movl $77, %ecx
    popq %rbx
    jmpq *__imp_ExitProcess(%rip)
.seh_endproc

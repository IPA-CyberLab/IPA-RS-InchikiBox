.text
.globl transform
transform:
    # Return the running accumulator after each input, with no final xor.
    xorl %eax, %eax
    movl $-1, %r8d
    .set j, 0
    .rept 32
    movzbl j(%rcx), %r9d
    crc32b %r9b, %eax
    crc32b j(%rcx), %r8d
    movl %eax, j*4(%rdx)
    movl %r8d, 128+j*4(%rdx)
    .set j, j+1
    .endr
    xorl %eax, %eax
    .set j, 0
    .rept 16
    crc32w j*2(%rcx), %eax
    movl %eax, 256+j*4(%rdx)
    .set j, j+1
    .endr
    xorl %r8d, %r8d
    .set j, 0
    .rept 8
    movl j*4(%rcx), %r9d
    crc32l %r9d, %r8d
    movl %r8d, 320+j*4(%rdx)
    .set j, j+1
    .endr
    movq $-1, %r8
    .set j, 0
    .rept 4
    crc32q j*8(%rcx), %r8
    movl %r8d, 352+j*4(%rdx)
    .set j, j+1
    .endr
    ret

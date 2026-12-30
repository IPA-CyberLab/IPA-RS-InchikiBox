.text
.globl transform
transform:
    movdqa (%rcx), %xmm0
    movdqa 16(%rcx), %xmm1
    # Extract signed elements into two independent integer registers.
    pextrb $3, %xmm0, %r8d
    movsbl %r8b, %r8d
    movq %r8, 0(%rdx)
    pextrb $15, %xmm0, %r9d
    movsbl %r9b, %r9d
    movq %r9, 8(%rdx)
    pextrw $0, %xmm0, %r8d
    movswl %r8w, %r8d
    movq %r8, 16(%rdx)
    pextrw $5, %xmm0, %r9d
    movswl %r9w, %r9d
    movq %r9, 24(%rdx)
    pextrb $13, %xmm0, %r8d
    movsbq %r8b, %r8
    movq %r8, 32(%rdx)
    pextrb $4, %xmm0, %r9d
    movsbq %r9b, %r9
    movq %r9, 40(%rdx)
    pextrw $4, %xmm0, %r8d
    movswq %r8w, %r8
    movq %r8, 48(%rdx)
    pextrw $7, %xmm0, %r9d
    movswq %r9w, %r9
    movq %r9, 56(%rdx)
    pextrd $1, %xmm0, %r8d
    movslq %r8d, %r8
    movq %r8, 64(%rdx)
    pextrd $3, %xmm0, %r9d
    movslq %r9d, %r9
    movq %r9, 72(%rdx)
    # Insert from memory.
    movdqa %xmm0, %xmm2
    pinsrb $14, 26(%rcx), %xmm2
    movdqa %xmm2, 80(%rdx)
    movdqa %xmm0, %xmm2
    pinsrw $1, 22(%rcx), %xmm2
    movdqa %xmm2, 96(%rdx)
    movdqa %xmm0, %xmm2
    pinsrd $3, 20(%rcx), %xmm2
    movdqa %xmm2, 112(%rdx)
    movdqa %xmm0, %xmm2
    pinsrq $0, 24(%rcx), %xmm2
    movdqa %xmm2, 128(%rdx)
    # Insert via a general-purpose register.
    movdqa %xmm1, %xmm2
    pextrb $13, %xmm0, %r8d
    pinsrb $0, %r8d, %xmm2
    movdqa %xmm2, 144(%rdx)
    movdqa %xmm1, %xmm2
    pextrw $1, %xmm0, %r8d
    pinsrw $5, %r8d, %xmm2
    movdqa %xmm2, 160(%rdx)
    movdqa %xmm1, %xmm2
    pextrd $3, %xmm0, %r8d
    pinsrd $0, %r8d, %xmm2
    movdqa %xmm2, 176(%rdx)
    movdqa %xmm1, %xmm2
    pextrq $0, %xmm0, %r8
    pinsrq $1, %r8, %xmm2
    movdqa %xmm2, 192(%rdx)
    # Store a single extracted element.
    movdqa %xmm1, 208(%rdx)
    pextrb $0, %xmm0, 223(%rdx)
    movdqa %xmm1, 224(%rdx)
    pextrw $2, %xmm0, 230(%rdx)
    movdqa %xmm1, 240(%rdx)
    pextrd $0, %xmm0, 244(%rdx)
    movdqa %xmm1, 256(%rdx)
    pextrq $1, %xmm0, 256(%rdx)
    # Transfer raw 32-bit fields, including NaN bit patterns.
    movdqa %xmm0, %xmm2
    insertps $0x95, %xmm1, %xmm2
    movdqa %xmm2, 272(%rdx)
    movdqa %xmm0, %xmm2
    insertps $0xe9, 28(%rcx), %xmm2
    movdqa %xmm2, 288(%rdx)
    movdqa %xmm1, 304(%rdx)
    extractps $2, %xmm0, 316(%rdx)
    movq $-1, %r8
    extractps $3, %xmm1, %r8d
    movq %r8, 320(%rdx)
    extractps $1, %xmm0, %r9d
    movq %r9, 328(%rdx)
    movdqa %xmm0, %xmm2
    insertps $0x72, %xmm2, %xmm2
    movdqa %xmm2, 336(%rdx)
    movdqa %xmm1, %xmm2
    insertps $0x18, %xmm0, %xmm2
    movdqa %xmm2, 352(%rdx)
    ret

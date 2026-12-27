// Copy including right-overlap. Load all four registers before storing.
.text
.globl copy64
.globl backward64
copy64:
backward64:
    ld1 {v31.16b, v0.16b, v1.16b, v2.16b}, [x1], #64
    st1 {v31.16b, v0.16b, v1.16b, v2.16b}, [x0], #64
    ret
.globl split32
split32:
    ld2 {v0.16b, v1.16b}, [x1]
    st1 {v0.16b, v1.16b}, [x0]
    ret
.globl split48
split48:
    ld3 {v5.8h, v6.8h, v7.8h}, [x1], #48
    st1 {v5.8h, v6.8h, v7.8h}, [x0]
    ret
.globl join48
join48:
    ld1 {v5.8h, v6.8h, v7.8h}, [x1]
    st3 {v5.8h, v6.8h, v7.8h}, [x0], #48
    ret
.globl split64
split64:
    mov x2, #64
    ld4 {v28.4s, v29.4s, v30.4s, v31.4s}, [x1], x2
    st1 {v28.4s, v29.4s, v30.4s, v31.4s}, [x0]
    ret
.globl join64
join64:
    ld1 {v28.4s, v29.4s, v30.4s, v31.4s}, [x1]
    st4 {v28.4s, v29.4s, v30.4s, v31.4s}, [x0]
    ret

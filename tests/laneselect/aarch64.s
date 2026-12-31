.text
.globl transform
transform:
    ldp q0, q1, [x0]
    .macro select size, pos, lanes:vararg
    mov v2.16b, v0.16b
    .irp slot,\lanes
    mov v2.\size\()[\slot], v1.\size\()[\slot]
    .endr
    str q2, [x1, #\pos]
    .endm
    select s, 0, 0,2
    select s, 16, 1,2
    select d, 32, 0
    select d, 48, 1
    select h, 64, 0,2,4,6
    select h, 80, 1,3,5,7
    select h, 96, 0,7
    select h, 112, 2,3,4,5

    .macro variable size, src, pos
    cmlt v2.\size, \src\().\size, #0
    bsl v2.16b, v1.16b, v0.16b
    str q2, [x1, #\pos]
    .endm
    eor v3.16b, v0.16b, v1.16b
    variable 16b, v3, 128
    variable 4s, v3, 144
    variable 2d, v3, 160
    variable 16b, v0, 176
    variable 4s, v0, 192
    variable 2d, v0, 208

    // Compare eight overlapping 4-byte windows with one fixed block.
    .macro sad source, left, right, pos
    .irp k,0,1,2,3
    ext v2.16b, v0.16b, v0.16b, #\left+\k
    dup v3.8b, \source\().b[\right+\k]
    .if \k == 0
    uabdl v4.8h, v2.8b, v3.8b
    .else
    uabal v4.8h, v2.8b, v3.8b
    .endif
    .endr
    str q4, [x1, #\pos]
    .endm
    sad v1, 0, 0, 224
    sad v1, 0, 4, 240
    sad v1, 0, 8, 256
    sad v1, 0, 12, 272
    sad v1, 4, 0, 288
    sad v1, 4, 4, 304
    sad v1, 4, 8, 320
    sad v1, 4, 12, 336
    sad v0, 4, 8, 352
    ret

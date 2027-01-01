.text
.globl transform
transform:
    ldp q0, q1, [x0]
    .macro shift op, shape, slot
    \op v2.\shape, v0.\shape, v1.\shape
    str q2, [x1, #(\slot*16)]
    .endm
    shift sshl,   16b, 0
    shift ushl,   16b, 1
    shift srshl,  16b, 2
    shift urshl,  16b, 3
    shift sqshl,  16b, 4
    shift uqshl,  16b, 5
    shift sqrshl, 16b, 6
    shift uqrshl, 16b, 7
    shift sshl,    8h, 8
    shift ushl,    8h, 9
    shift sqrshl,  8h, 10
    shift uqrshl,  8h, 11
    shift srshl,   4s, 12
    shift urshl,   4s, 13
    shift sqshl,   4s, 14
    shift uqshl,   4s, 15
    shift sshl,    2d, 16
    shift ushl,    2d, 17
    shift sqrshl,  2d, 18
    shift uqrshl,  2d, 19
    sqshl b2, b0, b1
    str q2, [x1, #320]
    uqrshl d2, d0, d1
    str q2, [x1, #336]
    shift ushl,    8b, 22
    ret

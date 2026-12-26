# The two architectures must show identical content in either launch order.
exercise_choices() {
    gesture 2 264 125 3 264 125
    expect_frame raise
    send 0 75 0 89 0 79 0 85 0 72 0 65 0 84 0 69 0 78 0 75 0 73 # KYOUHATENKI
    expect_frame kana
    send 0 32
    expect_frame first
    gesture 2 300 213
    expect_frame pressed
    printf '\376' >&7 # cancel capture on disconnect, retain composition
    expect_frame first
    gesture 2 300 213 3 300 213
    expect_frame select
    send 0 39 0 39
    expect_frame target
    send 0 51
    expect_frame number
    send 0 38
    expect_frame up
    send 0 40
    expect_frame number
    send 0 13
    expect_frame commit
    send 0 113
    expect_frame save
    gesture 2 558 165 3 558 165
    expect_frame read
    send 1 78 1 73 1 72 1 79 1 78 1 71 1 79 1 32
    expect_frame second
    send 1 27
    expect_frame cancel
    send 0 27
    expect_frame last
}

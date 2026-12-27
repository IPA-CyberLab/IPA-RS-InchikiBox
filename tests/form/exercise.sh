# The workspace chooses the recipient by focus and capture, independently
# of the stream tag and the order of the two worker processes.
press_form() {
    gesture 2 "$1" "$2" 3 "$1" "$2"
    expect_frame "$3"
}
exercise_form() {
    press_form 417 206 invalid
    press_form 113 122 focus
    send 1 78 1 73 1 72 1 79 1 78 # NIHON
    expect_frame kana
    send 0 32
    expect_frame convert
    send 0 13
    expect_frame commit
    text 1 茶
    expect_frame title
    send 0 9
    expect_frame amount
    text 1 4
    expect_frame count
    send 0 9
    expect_frame radio
    send 0 39
    expect_frame delivery
    press_form 266 165 urgent
    control 0 S
    expect_frame save
    press_form 432 210 send
    press_form 85 207 copy
    press_form 638 121 right
    control 0 V
    expect_frame paste
    text 0 の手配
    expect_frame suffix
    press_form 749 207 undo
    send 0 35
    expect_frame end
    text 0 と紅茶
    expect_frame second
    gesture 2 556 126 1 604 126
    expect_frame select
    printf '\376' >&7 # disconnect while dragging; keep the selection
    expect_frame select
    control 1 X
    expect_frame cut
    control 1 Z
    expect_frame recover
    send 0 9
    expect_frame quantity
    text 0 12
    expect_frame adjust
    press_form 829 208 stored
    press_form 927 211 answer
    press_form 677 121 other
    control 0 A
    expect_frame all
    control 0 C
    press_form 235 123 left
    control 0 A
    expect_frame mark
    press_form 157 204 return
    control 0 Z
    expect_frame restore
}

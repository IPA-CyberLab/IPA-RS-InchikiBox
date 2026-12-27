# Screen locations are chosen by the two PEs, independent of startup order.
press_courier() {
    gesture 2 "$1" "$2" 3 "$1" "$2"
    expect_frame "$3"
}
edit_courier() {
    text 1 "${1:-明日の打ち合わせ}"
    expect_frame draft
    control 0 S
    expect_frame saved
    press_courier 645 119 focus
    text 0 "${2:-午前十時です}"
    expect_frame answer
    press_courier 431 163 delivered
    postcard_disconnect
    expect_frame reconnect
    press_courier 908 244 confirmed
    press_courier 925 162 reply
    press_courier 422 245 seen
}
resume_courier() {
    press_courier 176 158 cleared
    press_courier 102 118 editing
    text 0 了解しました
    expect_frame updated
    send 208 2 13 0
    expect_frame second
}

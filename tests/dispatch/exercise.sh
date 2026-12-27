# The four lists overlap other controls. Test row selection both above
# and below the closed field, and a restored overlay on reconnect.
dispatch_click() {
    gesture 2 "$1" "$2" 3 "$1" "$2"
    expect_frame "$3"
}
exercise_dispatch() {
    dispatch_click 238 115 cities
    gesture 1 113 182
    expect_frame hover
    postcard_disconnect
    expect_frame reconnect
    dispatch_click 113 182 nagoya
    send 0 9
    expect_frame service
    send 0 115
    expect_frame open
    send 0 40
    expect_frame next
    send 0 13
    expect_frame express
    dispatch_click 79 244 sizes
    dispatch_click 73 288 medium
    dispatch_click 459 244 above
    dispatch_click 313 110 morning
    control 0 S
    expect_frame saved
    dispatch_click 421 284 sent
    dispatch_click 719 114 branch
    dispatch_click 616 314 sapporo
    dispatch_click 953 117 services
    dispatch_click 801 184 chilled
    dispatch_click 670 240 boxes
    dispatch_click 618 310 large
    dispatch_click 916 242 times
    dispatch_click 819 197 evening
    dispatch_click 821 284 stored
    dispatch_click 923 283 reply
}
resume_dispatch() {
    dispatch_click 96 116 again
    send 1 27
    expect_frame cancel
    dispatch_click 420 283 resend
}

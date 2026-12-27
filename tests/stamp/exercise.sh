# Absolute screen coordinates. The PE declares the same positions
# independently of process launch order.
stamp_click() {
    gesture 2 "$1" "$2" 3 "$1" "$2"
    expect_frame "$3"
}
edit_stamps() {
    stamp_click 195 299 yellow
    # Wait for the guest to draw each sample. Adjacent mouse moves
    # can coalesce in the input queue when sent in the same packet.
    gesture 2 92 92
    expect_frame sun
    gesture 1 108 92
    expect_frame short
    gesture 1 124 92 3 124 92
    expect_frame stripe
    stamp_click 81 334 undo
    stamp_click 92 92 sun
    control 0 S
    expect_frame saved
    stamp_click 268 334 sent
    postcard_disconnect
    expect_frame reconnect
    stamp_click 909 334 imported
    stamp_click 664 299 mint
    stamp_click 564 92 corner
    stamp_click 670 334 stored
    stamp_click 769 334 reply
}
resume_stamps() {
    stamp_click 269 334 resend
    stamp_click 772 334 returned
}

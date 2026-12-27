# Use the same screen coordinates with either PE startup order.
shelf_click() {
    gesture 2 "$1" "$2" 3 "$1" "$2"
    if [[ $# == 3 ]]; then expect_frame "$3"; fi
}
edit_shelf() {
    text 0 予定
    send 0 9
    text 0 "${1:-来週の会議}"
    expect_frame draft
    shelf_click 284 242 shared
    shelf_click 606 126 opened
    shelf_click 800 199
    control 0 A
    text 0 "${2:-午後三時から}"
    expect_frame editing
    shelf_click 310 198
    control 0 A
    text 0 "${3:-午前十時から}"
    control 0 S # This guest binds Ctrl+S to create without replacement.
    expect_frame duplicate
    send 208 3 83 0 # Ctrl+Shift+S allows updating the opened document.
    expect_frame conflict
    postcard_disconnect
    expect_frame reconnect
    shelf_click 784 242 refused
    shelf_click 799 130
    control 0 A
    text 0 控え
    shelf_click 888 244 copied
    shelf_click 801 128
    control 0 A
    text 0 返信
    shelf_click 928 129 renamed
    shelf_click 665 304 archived
    shelf_click 170 92 archive
    shelf_click 107 128 other
}
resume_shelf() {
    shelf_click 599 130 reviewed
    shelf_click 170 92 archiveagain
    shelf_click 98 125 readreply
    shelf_click 160 305 restored
    shelf_click 583 155 peerreply
}

open_notes() {
    layout_quartet "$1"
    next=1
    previous=2
    if [[ $1 == reverse ]]; then next=2; previous=1; fi
    start
}
compose_notes() {
    text 0 "便せんと切手"
    send 0 13
    text 0 "青い封筒"
    control 0 S
    expect_frame first
    control 0 N
    expect_frame stacked
    # Each selection and its following chord travel in the same batch.
    send 224 "$next" 0 0 208 2 68 0
    text 0 "明日１０時に電話"
    expect_frame hidden
    postcard_disconnect
    expect_frame hidden
    control 0 S
    expect_frame second
    send 224 "$next" 0 0
    text 0 "午後に図書館へ"
    send 0 13
    text 0 "予約の本を返す"
    control 0 S
    expect_frame third
    send 224 "$next" 0 0
    text 0 "雨の日は早めに"
    control 0 S
    expect_frame fourth
    send 224 "$next" 0 0
    expect_frame stacked
    send 224 "$previous" 0 0 208 2 78 0
    expect_frame spread
}
edit_notes() {
    gesture 2 580 292 3 580 292
    expect_frame marked
    gesture 2 707 292 3 707 292
    expect_frame saved
    # Discard only the unsaved text at shutdown.
    gesture 2 578 242 3 578 242
    text 0 "仮のメモ"
    expect_frame unsaved
}
window_actions() {
    text 0 "手帳と便せん"
    send 0 13
    text 0 "いつもの本屋へ"
    send 224 4 0 0
    expect_frame wide
    gesture 2 852 168 3 852 168
    text 0 "駅前で待ち合わせ"
    expect_frame detail
    postcard_disconnect
    expect_frame detail
    send 224 5 0 0
    expect_frame narrow
    # Each command is delivered to the next foreground owner, even
    # when the viewer sends all four in a single batch.
    send 224 3 0 0 224 3 0 0 224 3 0 0 224 3 0 0
    expect_frame parked
    # With no visible window, select the original first note in
    # either launch order. This must also restore the parked popup.
    send 224 "$next" 0 0
    expect_frame single
    send 224 4 0 0
    expect_frame detail
    send 224 3 0 0
    expect_frame parked
    if [[ $next == 1 ]]; then
        send 224 5 0 0
    else
        send 224 "$next" 0 0
    fi
    expect_frame detail
    control 0 N
    expect_frame onetop
    control 0 N
    expect_frame narrow
}

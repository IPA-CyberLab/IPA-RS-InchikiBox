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

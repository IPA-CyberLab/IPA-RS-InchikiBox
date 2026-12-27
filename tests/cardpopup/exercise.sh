exchange_cards() {
    expect_frame start
    text 0 '海辺の朝'
    expect_frame draft
    send 0 113
    expect_frame palette
    send 0 40
    expect_frame first
    send 0 40
    expect_frame plumselected
    send 0 13
    expect_frame plum
    gesture 4 350 131 5 350 131
    expect_frame mouse
    gesture 4 380 205 5 380 205
    expect_frame important
    send 0 114
    expect_frame edit
    send 0 65
    expect_frame selection
    send 0 116
    expect_frame delivered
    gesture 2 622 170 3 622 170
    send 0 117
    expect_frame imported
    gesture 4 957 280 5 957 280
    expect_frame edge
    postcard_disconnect
    expect_frame cancelled
    send 0 113
    expect_frame again
    send 0 27
    expect_frame closed
    send 0 114
    expect_frame otheredit
    send 0 65
    text 0 '山の夕方'
    send 0 116
    expect_frame reply
}

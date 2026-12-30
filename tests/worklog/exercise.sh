worklog_write() {
    expect_frame start
    send 0 13
    expect_frame missing
    text 0 '東京行きの準備'
    expect_frame draft
    send 0 13
    expect_frame first
    send 0 113
    text 0 '雨のため予定を変更'
    gesture 2 181 224 3 181 224
    expect_frame second
    # Pick the oldest item, copy just its text, paste in the peer.
    gesture 2 742 176 3 742 176
    control 0 C
    expect_frame copied
    gesture 2 211 181 3 211 181
    control 0 V
    expect_frame pasted
    text 0 '完了'
    gesture 2 120 108 3 120 108
    send 0 13
    expect_frame third
    # Exercise a burst with the viewer busy repainting.
    send 0 113 0 113
    text 0 $'強風で運休\n'
    send 0 113
    text 0 $'バスに乗車\n'
    text 0 $'東京駅に到着\n'
    expect_frame timeline
    gesture 2 675 109 3 675 109
    expect_frame filtered
    send 0 114
    expect_frame errors
    send 0 114 0 40 0 40 0 40 0 40 0 40
    expect_frame scrolled
    send 0 38
    expect_frame previous
    postcard_disconnect
    expect_frame previous
    send 0 114
    control 0 S
    expect_frame saved
}
worklog_read() {
    expect_frame start
    gesture 2 642 309 3 642 309
    expect_frame opened
    gesture 2 195 177 3 195 177
    text 0 $'新しい旅\n'
    expect_frame preserved
    gesture 2 918 308 3 918 308
    expect_frame latest
    control 0 O
    expect_frame reopened
}

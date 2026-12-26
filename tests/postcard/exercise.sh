# All coordinates are absolute. Text and keys intentionally specify
# both stream tags, independently of the guest with the active child.
exercise_postcard() {
    gesture 2 123 151 3 123 151
    expect_frame focus
    send 1 78 1 73 1 72 1 79 1 78 1 32
    expect_frame composition
    send 1 13
    expect_frame commit
    text 1 からおはよう
    expect_frame greeting
    gesture 2 385 226
    expect_frame hold
    gesture 1 610 153
    expect_frame outside
    gesture 1 385 226
    expect_frame hold
    postcard_disconnect # reconnect with capture active, no click on release
    expect_frame cancel
    gesture 2 390 225 3 390 225
    expect_frame sent
    gesture 2 690 155 3 690 155
    expect_frame right
    text 0 こちらは晴れです
    expect_frame reply
    gesture 2 892 217 3 892 217
    expect_frame respond
    gesture 2 588 220 3 588 220
    expect_frame clear
    gesture 2 726 221 3 726 221
    expect_frame latin
    send 0 72 0 69 0 76 0 76 0 79
    expect_frame typed
    send 0 13
    expect_frame twice
    gesture 2 90 144 3 90 144
    expect_frame front
    gesture 8 95 150
    expect_frame history
    gesture 9 95 150
    expect_frame last
}

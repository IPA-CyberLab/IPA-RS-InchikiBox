# Exercise three distinct results, and inspect the persisted state with
# an independent reader after the broker and both processes have exited.
review_prompt() {
    gesture 2 126 123 3 126 123
    text 1 煎茶
    expect_frame entry
    control 0 S
    expect_frame prompt
}
exercise_review() {
    review_prompt
    postcard_disconnect
    expect_frame prompt
    send 1 27
    expect_frame cancelled
    stop
    build/dirunit EmptyOrders "$volume"

    # Only a deliberate confirmation may create the two order files.
    start
    expect_frame empty
    review_prompt
    send 0 9
    expect_frame selected
    send 1 13
    expect_frame saved
    gesture 2 577 123 3 577 123
    text 0 煎茶
    expect_frame east
    gesture 2 823 205 3 823 205
    expect_frame eastask
    gesture 2 371 250 3 371 250
    expect_frame eastsave
    stop
    build/dirunit Sencha "$volume"

    # Declining a replacement restores the saved order. Each branch
    # should then be able to send it to the other one by WM_COPYDATA.
    start
    expect_frame restart
    gesture 2 103 121 3 103 121
    control 0 A
    text 0 玄米茶
    expect_frame edit
    control 0 S
    expect_frame replace
    gesture 2 510 254 3 510 254
    expect_frame dropped
    gesture 2 419 211 3 419 211
    expect_frame sent
    gesture 2 924 201 3 924 201
    expect_frame returned
    stop
    build/dirunit Sencha "$volume"
    start
    expect_frame restart
    stop
    build/dirunit Sencha "$volume"
}

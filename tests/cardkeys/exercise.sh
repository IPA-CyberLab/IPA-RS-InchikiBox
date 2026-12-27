exchange_cards() {
    expect_frame start
    send 0 121 0 70
    expect_frame shortcuts
    send 0 27 0 27
    # Disabled before any save, even when invoked with an accelerator.
    control 0 R
    expect_frame blocked
    text 0 '海辺の朝'
    expect_frame draft
    send 0 121 0 86
    expect_frame header
    # Enter the resource menu with the arrow keys. Back up to the
    # second level and re-enter with the shortcut letters.
    send 0 39
    expect_frame child
    send 0 39
    expect_frame grandchild
    send 0 37
    expect_frame returned
    send 0 80 0 65
    expect_frame plum
    # F4 changes the important flag. F5 and F6 deliver and import.
    send 0 115
    expect_frame important
    control 0 S
    expect_frame saved
    text 0 '！'
    expect_frame extra
    control 0 R
    expect_frame reloaded
    send 0 116
    expect_frame delivered
    gesture 2 622 170 3 622 170
    send 0 117
    expect_frame imported
    gesture 2 720 60 3 720 60
    expect_frame right
    gesture 1 722 85
    expect_frame rightchild
    gesture 1 588 85
    expect_frame rightlast
    postcard_disconnect
    expect_frame cancelled
    # Take the left-opening branch again after capture cancellation.
    # Adjacent unconsumed motion may coalesce. Wait for the parent
    # to become visible before entering the newly displayed pane.
    gesture 2 720 60 3 720 60
    expect_frame right
    gesture 1 722 85
    expect_frame rightchild
    gesture 1 588 85
    expect_frame rightlast
    gesture 2 456 88 3 456 88
    expect_frame teal
    send 0 121 0 69 0 65
    text 0 '山の夕方'
    send 0 116
    expect_frame reply
}

exchange_cards() {
    expect_frame start
    # Move across the bar, then cancel while a popup owns the pointer.
    gesture 2 43 60 3 43 60
    expect_frame mousefile
    gesture 1 129 60
    expect_frame editmenu
    postcard_disconnect
    expect_frame start
    send 0 121
    expect_frame top
    send 0 40
    expect_frame files
    send 0 27 0 27
    expect_frame start
    text 0 '海辺の朝'
    expect_frame draft
    send 0 121 0 86
    expect_frame palettes
    send 0 65
    expect_frame plum
    send 0 121 0 86 0 73
    expect_frame starred
    send 0 121 0 68
    expect_frame delivered
    # Save and restore from the first menu. Test radio and check flags.
    send 0 121 0 86
    expect_frame checked
    send 0 27 0 27
    text 0 '！'
    expect_frame unsaved
    send 0 121 0 70 0 82
    expect_frame reloaded
    # Copy the draft using editing commands by position.
    send 0 121 0 69 0 65
    expect_frame selected
    send 0 121 0 69 0 67
    expect_frame copied
    gesture 2 622 170 3 622 170
    expect_frame right
    # Paste and turn it into a reply.
    send 0 121 0 69 0 80
    expect_frame pasted
    send 0 121 0 69 0 65
    text 0 '山の夕方'
    expect_frame reply
    # Select the other palette with pointer hit testing in a second process.
    gesture 2 720 61 3 720 61
    expect_frame viewright
    gesture 2 733 87 3 733 87
    expect_frame teal
    gesture 2 789 60 3 789 60
    expect_frame received
    # Use the direct import action, not a clipboard read.
    gesture 2 372 60 3 372 60
    expect_frame import
    send 0 121 0 70 0 82
    expect_frame restored
}

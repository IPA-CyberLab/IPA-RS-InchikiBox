exercise_icons() {
    expect_frame start
    # The first owner uses Unicode and version 4. Hover and click.
    gesture 1 1002 362
    expect_frame inbox
    gesture 2 1002 362 3 1002 362
    expect_frame one
    # Releasing outside the icon must not change either counter.
    gesture 2 1002 362 1 974 362 3 974 362
    expect_frame memo
    gesture 2 974 362 3 974 362
    expect_frame both
    gesture 1 400 301
    expect_frame away
    # Hide one icon without unregistering it. The other moves right.
    gesture 2 111 242 3 111 242
    expect_frame hidden
    gesture 2 1002 362 3 1002 362
    expect_frame second
    gesture 4 1002 362 5 1002 362
    expect_frame reset
    gesture 2 111 242 3 111 242
    expect_frame shown
    gesture 4 1002 362 5 1002 362
    expect_frame clear
    gesture 2 877 242 3 877 242
    expect_frame removed
    gesture 2 877 242 3 877 242
    expect_frame restored
    gesture 2 1002 362
    expect_frame pressed
    postcard_disconnect
    expect_frame reconnected
    gesture 3 1002 362
    expect_frame clearagain
    gesture 2 1002 362 3 1002 362
    expect_frame final
    # The v4 app gives focus back after activation. The other app uses
    # the legacy right-button pair. Its counter is already clear.
    send 224 8 0 0
    expect_frame key
    send 0 32
    expect_frame keyselect
    send 208 1 121 0
    expect_frame keymenu
    send 0 37
    expect_frame keyleft
    send 0 13
    expect_frame keylegacy
    send 224 8 0 0
    expect_frame keyagain
    send 0 27
    expect_frame keyescape
    send 224 8 0 0
    expect_frame keybefore
    postcard_disconnect
    expect_frame keyafter
    # Submit NIF_INFO in both wire formats before opening either notice.
    gesture 2 281 63 3 281 63
    expect_frame info
    gesture 2 781 63 3 781 63
    expect_frame queued
    gesture 2 836 304 1 498 321 3 498 321
    gesture 2 836 304 3 836 304
    expect_frame next
    gesture 2 836 304 3 836 304
    expect_frame opened
    gesture 2 281 63 3 281 63
    expect_frame resend
    gesture 2 281 63 3 281 63
    expect_frame cancelinfo
}

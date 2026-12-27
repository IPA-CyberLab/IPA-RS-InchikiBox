# A process's role and seat in the broker deliberately change independently.
# Each placement uses the same two PEs twice. Keep their actual ISA visible.
layout_board() {
    if [[ $1 == forward ]]; then
        left=x86_64
        right=aarch64
        options=(--process-args 1 1 --process-args 2 2 --process-args 3 3 --process-args 4 4)
    else
        left=aarch64
        right=x86_64
        options=(--process-args 1 4 --process-args 2 3 --process-args 3 2 --process-args 4 1)
    fi
    options+=(--extra-window "$program/$left.exe" --extra-window "$program/$right.exe")
}
board_click() {
    local x=$(($1*252+16+$2)) y=$(($3+20))
    gesture 2 "$x" "$y" 3 "$x" "$y"
}
add_card() {
    board_click "$1" 62 245
    text 1 "$2"
    send 0 13
}
advance_lane() {
    if [[ -n ${window_step:-} ]]; then
        # With reverse launch slots the previous window is the next
        # logical lane. Select and transfer in the same HTTP batch.
        send 224 "$window_step" 0 0 208 2 39 0
    else
        board_click "$1" 90 284
    fi
}
edit_board() {
    add_card 0 "${1:-伝票の確認}"
    expect_frame add
    board_click 0 145 284
    expect_frame priority
    board_click 0 90 284
    expect_frame transfer
    add_card 0 "${2:-書類の整理}"
    expect_frame second
    advance_lane 1
    expect_frame check
    # Keep an uncommitted edit in a different lane through reconnect.
    board_click 1 53 245
    text 0 "${3:-東京店へ連絡}"
    expect_frame draft
    postcard_disconnect
    expect_frame draft
    advance_lane 2
    expect_frame done
    board_click 1 198 245
    expect_frame three
    add_card 2 "${4:-荷物の計量}"
    expect_frame four
    board_click 3 34 284
    expect_frame back
    board_click 2 111 119
    expect_frame selected
    board_click 2 91 284
    expect_frame lanes
}
reopen_board() {
    if [[ -n ${window_step:-} ]]; then
        send 224 "$window_step" 0 0 224 "$window_step" 0 0 208 2 68 0
        expect_frame confirm
        control 0 D
    else
        board_click 2 196 284
        expect_frame confirm
        board_click 2 196 284
    fi
    expect_frame removed
    board_click 1 33 284
    expect_frame earlier
    board_click 0 110 118
    expect_frame again
    control 0 U
    expect_frame urgent
}

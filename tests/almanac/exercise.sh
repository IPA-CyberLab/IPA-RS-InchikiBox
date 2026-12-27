open_months() {
    case $1 in
        forward|swap) left=x86_64 right=aarch64 ;;
        reverse|cross) left=aarch64 right=x86_64 ;;
        *) return 2 ;;
    esac
    case $1 in
        forward|cross) options=(--process-args 1 1 --process-args 2 2) ;;
        reverse|swap) options=(--process-args 1 2 --process-args 2 1) ;;
    esac
    start
}
act_on_months() {
    expect_frame start
    gesture 2 198 137 3 198 137
    expect_frame december
    gesture 2 883 137 3 883 137
    expect_frame january
    # Drag the second window over the first. Choose an exposed day
    # under the new origin, then cancel a different drag by detaching.
    gesture 2 656 38 1 387 53 3 387 53
    expect_frame overlap
    gesture 2 370 186 3 370 186
    expect_frame shared
    gesture 2 358 53 1 140 1
    expect_frame dragging
    postcard_disconnect
    expect_frame shared
    gesture 2 727 376 1 512 228 3 512 228
    expect_frame smaller
    # The close gesture never finishes over the close button.
    gesture 2 544 52 1 504 110 3 504 110
    gesture 2 497 52 3 497 52
    expect_frame larger
    gesture 2 952 10 3 952 10
    expect_frame smaller
    gesture 2 453 52 3 453 52
    expect_frame parked
    send 224 1 0 0
    expect_frame smaller
    resize_edges
}
resize_edges() {
    local edge x y dx dy
    # Verify every WMSZ_* edge, then drag its new position back. In
    # particular, the opposite edge must stay fixed on left/top drags.
    while read -r edge x y dx dy; do
        gesture 2 "$x" "$y" 1 "$((x+dx))" "$((y+dy))" 3 "$((x+dx))" "$((y+dy))"
        expect_frame "$edge"
        gesture 2 "$((x+dx))" "$((y+dy))" 1 "$x" "$y" 3 "$x" "$y"
        expect_frame smaller
    done <<'EDGES'
left 261 185 -32 0
right 571 184 63 0
top 407 37 0 -24
northwest 262 37 -32 -24
northeast 572 37 63 -24
bottom 405 322 0 39
southwest 262 323 -32 39
southeast 572 323 63 39
EDGES
    gesture 2 571 175 1 756 175
    expect_frame resizing
    gesture 6 0 0
    expect_frame smaller
}

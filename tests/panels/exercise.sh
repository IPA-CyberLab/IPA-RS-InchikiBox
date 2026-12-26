# Absolute screen coordinates, irrespective of the process order.
gesture() {
    local -a bytes=()
    local x y flags
    while (( $# )); do
        x=$2 y=$3
        flags=$(( $1 | ((x>>8 & 1)<<4) | ((y>>8)<<6) ))
        bytes+=($((128+(x>>9))) "$flags" $((x&255)) $((y&255)))
        shift 3
    done
    send "${bytes[@]}"
}
exercise_panels() {
    # One request crosses onto an overlapping, initially higher peer.
    gesture 2 140 46 1 600 97 3 600 97
    expect_frame moved
    gesture 2 580 96 1 967 366
    expect_frame edge
    gesture 6 0 0
    expect_frame return
    gesture 2 580 96 1 66 0
    expect_frame negative
    printf '\376' >&7 # reconnect during drag
    expect_frame cancel
    gesture 4 580 96 5 580 96
    expect_frame raised
    # Deliberately name different slots for committed text and key strokes.
    text 1 $'出発の予定\n上野駅で集合'
    expect_frame draft
    control 0 S
    expect_frame saved
    gesture 2 575 164 3 575 164
    expect_frame read
    control 0 A
    expect_frame select
    control 0 C
    expect_frame copy
    control 0 N
    expect_frame new
    control 0 V
    expect_frame paste
    control 0 S
    expect_frame both
    send 0 27
    expect_frame last
}

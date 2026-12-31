press_traffic() {
    gesture 2 "$1" 152 3 "$1" 152
    expect_frame "$2"
}
prime_traffic() {
    press_traffic 258 small
    press_traffic 619 ipv6
    press_traffic 930 large
    press_traffic 352 middle
}
exchange_traffic() {
    prime_traffic
    postcard_disconnect
    expect_frame reattach
    press_traffic 566 ipv4
    press_traffic 752 return
}
traffic_rounds() {
    # Use the exact PPMs expected of RDP in the non-RDP viewer too.
    # Keep temporary frames under this test's directory.
    local frame_dir=$dir digest path i x
    while read -r digest path; do expected[$path]=$digest; done <tests/traffic/rounds.sha256
    prime_traffic
    if [[ ${1:-} == --stream ]]; then cat "$dir/traffic-middle.ppm"; fi
    for ((i=1; i<=32; i++)); do
        if ((i % 2)); then x=258; else x=930; fi
        press_traffic "$x" "round$i"
        if [[ ${1:-} == --stream ]]; then cat "$dir/traffic-round$i.ppm"; fi
        unlink "$dir/traffic-round$i.ppm"
    done
}

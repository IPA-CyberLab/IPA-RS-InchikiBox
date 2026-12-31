press_traffic() {
    gesture 2 "$1" 152 3 "$1" 152
    expect_frame "$2"
}
exchange_traffic() {
    press_traffic 258 small
    press_traffic 619 ipv6
    press_traffic 930 large
    press_traffic 352 middle
    postcard_disconnect
    expect_frame reattach
    press_traffic 566 ipv4
    press_traffic 752 return
}

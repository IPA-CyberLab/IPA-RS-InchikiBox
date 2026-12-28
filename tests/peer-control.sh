barrier() {
    local phase
    printf %s "$1" >&5
    if ! IFS= read -t 30 -r -N1 phase <&4 || [[ $phase != "$1" ]]; then
        echo "$mode did not meet its peer at $1" >&2
        exit 1
    fi
}
deny_other() {
    local ack
    printf '\375' >&7
    IFS= read -t 8 -r -N1 ack <&8
    [[ $ack == R ]]
}

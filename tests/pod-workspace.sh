# Raw socket viewer uses the same keystrokes and visual records as the web
# client. There is no HTTP body length or test-control byte on this pipe.
viewer_layout=--workspace
viewer_bytes=1179664
send() {
    local raw
    printf -v raw '\\%03o' "$@"
    printf '%b' "$raw" >&7
}
expect_frame() {
    local digest name=$project-$1.ppm
    for _ in {1..40}; do
        digest=$(timeout 6 dd bs="$viewer_bytes" iflag=fullblock count=1 status=none <&8 | sha256sum)
        if [[ ${digest%% *} == "${expected[$name]}" ]]; then return; fi
    done
    echo "$name not received on the local socket" >&2
    exit 1
}
open_view() {
    build/seat "$viewer_layout" attach "$dir/exchange/private" <"$dir/input" >"$dir/output" &
    viewer=$!
    exec 7>"$dir/input" 8<"$dir/output"
}
close_view() {
    exec 7>&-
    cat <&8 >/dev/null
    wait "$viewer"
    exec 8<&-
}
postcard_disconnect() {
    close_view
    build/seat "$viewer_layout" ready "$dir/exchange/private"
    open_view
}
launch() {
    local ready
    select_plan any "$1"
    mkdir -m2770 "$dir/exchange"
    read_command private-socket seat
    "${command[@]}"
    if [[ $1 == new ]]; then
        read_command provision-state inchiki
        "${command[@]}"
        if [[ -n ${setup_arch:-} ]]; then
            read_command install-kanban inchiki
            mv "$dir/setup.exe" "$dir/pe/setup.exe"
            "${command[@]}"
            unlink "$dir/pe/setup.exe"
        fi
    fi
    read_command runtime seat
    build/seat --notify "${command[@]:1}" >"$dir/start" &
    pid=$!
    read -r ready <"$dir/start"
    [[ $ready == R ]]
    build/seat "$viewer_layout" ready "$dir/exchange/private"
    open_view
}
close_workspace() {
    send 0 27
    cat <&8 >/dev/null
    wait "$viewer"
    wait "$pid"
    exec 7>&- 8<&-
    rmdir "$dir/exchange/private" "$dir/exchange"
}

# The tall seat deliberately has a different socket. This test uses the raw
# P6 stream so its reference images are independent of the RDP codec.
layout=--workspace-720
start() {
    local ready
    mkfifo "$dir/ready"
    build/seat "$layout" --volume-kib 1024 --interactive --notify "${options[@]}" serve "$host" \
        build/inchiki "$program/$left.exe" "$program/$right.exe" fonts/IB16.ibf \
        --state "$volume" >"$dir/ready" &
    seat=$!
    read -r ready <"$dir/ready"
    unlink "$dir/ready"
    [[ $ready == R && -S $host/display720 && ! -e $host/display ]]
    if build/seat --workspace ready "$host" 2>"$dir/mismatch"; then exit 1; fi
    grep -Fq 'cannot connect socket' "$dir/mismatch"
    coproc TALL { exec build/seat "$layout" attach "$dir"; }
    viewer=$TALL_PID
    exec 7>&"${TALL[1]}" 8<&"${TALL[0]}"
}
send() {
    local packet
    printf -v packet '\\%03o' "$@"
    printf '%b' "$packet" >&7
}
expect_frame() {
    local path="appdesk-$1.ppm" actual attempt
    for attempt in {1..40}; do
        timeout 8 dd iflag=fullblock bs=2211856 count=1 status=none <&8 >"$dir/frame"
        [[ $(stat -c%s "$dir/frame") == 2211856 ]]
        actual=$(sha256sum "$dir/frame")
        if [[ ${actual%% *} == "${expected[$path]}" ]]; then
            cp "$dir/frame" "build/folio-check/720-$path"
            return
        fi
    done
    echo "720: $path did not arrive, last $actual" >&2
    exit 1
}
stop() {
    send 0 27
    timeout 10 cat <&8 >/dev/null
    wait "$viewer"
    exec 7>&- 8<&-
    wait "$seat"
    [[ ! -e $host/display720 ]]
    build/dirunit --volume-kib 1024 DeskTall "$volume"
}
build/inchiki --volume-kib 1024 --create-state "$volume"
open_apps x86_64 aarch64
expect_frame start
click 0 245 335
expect_frame paper
text 0 '今日の計算'
send 0 13
expect_frame written
click 0 117 185
expect_frame calc
text 0 '123+45='
expect_frame summed
control 0 C
expect_frame copied
click 0 117 114
expect_frame return
control 0 V
expect_frame paste
click 1 178 610
text 0 'これは最終行です'
expect_frame lower
send 0 116
expect_frame dirty
click 1 408 660
expect_frame saved
send 0 116
expect_frame read
send 224 4 0 0
expect_frame zoom
send 224 5 0 0
expect_frame restore
stop
open_apps aarch64 x86_64
expect_frame restart
send 0 49
expect_frame reopened
stop
echo '1024x720 P6 checked 13 lines, save, reload, maximize, restart on reversed guest CPUs'

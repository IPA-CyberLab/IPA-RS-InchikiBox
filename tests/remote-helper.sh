# Shared workspace, viewer and input lifecycle for the local UI tests.
# A process's role and seat in the broker deliberately change independently.
# Each placement uses the same two PEs twice. Keep their actual ISA visible.
layout_quartet() {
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
# Vary which ISA owns each role independently of the order of startup.
open_desktop_pair() {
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
start() {
    local second_program=$program
    if [[ $mode == post932 ]]; then second_program=tests/postcard; fi
    mkfifo "$dir/stop" "$dir/credentials" "$dir/ready"
    build/seat "$layout" --interactive --notify "${options[@]}" serve "$host" build/inchiki "$program/$left.exe" \
        "$second_program/$right.exe" fonts/IB16.ibf --state "$volume" >"$dir/ready" &
    seat=$!
    local ready
    read -r ready <"$dir/ready"
    unlink "$dir/ready"
    [[ $ready == R && -S $host/display ]]
    if [[ $mode == tunnel ]]; then
        build/seat "$layout" export "$host" <"$dir/keys" >"$dir/pixels" &
        exporter=$!
        build/seat "$layout" import "$dir" >"$dir/keys" <"$dir/pixels" &
        importer=$!
        ready=
        for _ in {1..200}; do
            if [[ -S $dir/display ]] && build/seat "$layout" ready "$dir" 2>/dev/null; then
                ready=R
                break
            fi
            sleep 0.01
        done
        [[ $ready == R ]]
    fi
    start_viewer "$@"
}
# Also used by tests that launch the broker from a rendered Pod manifest.
start_viewer() {
    build/seat "$layout" web "$dir" 8841 <"$dir/stop" >"$dir/credentials" &
    server=$!
    exec 9>"$dir/stop" 6<"$dir/credentials"
    unlink "$dir/stop"
    unlink "$dir/credentials"
    local origin
    read -r origin <&6
    [[ $origin == http://127.0.0.1:8841/ ]]
    coproc VIEW { exec build/web-test "$dir" "$layout-viewer" "$@"; }
    viewer=$VIEW_PID
    exec 7>&"${VIEW[1]}" 8<&"${VIEW[0]}"
    dd iflag=fullblock bs=32 count=1 status=none <&6 >&7
    exec 6<&-
}
stop() {
    printf '\377' >&7
    wait "$viewer"
    exec 7>&- 8<&-
    stop_desktop
}
stop_desktop() {
    printf '\n' >&9
    wait "$server"
    exec 9>&-
    local close='\0\033\1\033'
    if [[ $layout == --workspace ]]; then close='\0\033'; fi
    printf '%b' "$close" | build/seat "$layout" attach "$dir" >/dev/null
    wait "$seat"
    if [[ $mode == tunnel ]]; then
        wait "$exporter"
        wait "$importer"
        [[ ! -e $host/display ]]
    fi
    [[ ! -e $dir/display && ! -e $dir/web ]]
}
expect_frame() {
    local path actual received rc attempt
    if [[ $layout == --workspace ]]; then path="$mode-$1.ppm"; else path="$left-$1.ppm"; fi
    local reference=$path
    if [[ $mode == post932 ]]; then reference="postcard-$1.ppm"; fi
    for attempt in {1..32}; do
        printf '\0' >&7
        rc=0
        timeout "${2:-5}" dd iflag=fullblock bs=1179664 count=1 status=none <&8 >"$dir/frame" || rc=$?
        received=$(stat -c%s "$dir/frame")
        if ((rc || received != 1179664)); then
            echo "$path frame $attempt: read rc=$rc bytes=$received/1179664" >&2
            break
        fi
        actual=$(sha256sum "$dir/frame")
        if [[ ${actual%% *} == "${expected[$reference]}" ]]; then
            cp "$dir/frame" "${frame_dir:-build/folio-check}/$path"
            return
        fi
    done
    echo "$path did not arrive (last=${actual:-none})" >&2
    exit 1
}
postcard_disconnect() { printf '\376' >&7; }
send() {
    local packet
    printf -v packet '\\%03o' "$#" "$@"
    printf '%b' "$packet" >&7
}
text() {
    local s=$2 i c
    local -a bytes=()
    for ((i=0; i<${#s}; i++)); do
        printf -v c '%d' "'${s:i:1}"
        if [[ $c == 10 ]]; then bytes+=("$1" 13)
        else bytes+=("$((192+$1))" 0 "$((c&255))" "$((c>>8))"); fi
    done
    if [[ ${3:-} == raw ]]; then
        # Direct --interactive input omits the seat packet length.
        local packet
        printf -v packet '\\%03o' "${bytes[@]}"
        printf '%b' "$packet" >&7
    else
        send "${bytes[@]}"
    fi
}
click() {
    local id=$((128+$1)) x=$(($2&255)) y=$(($3&255)) high=$((($2>>8)<<4|($3>>8)<<6))
    send "$id" "$((high|2))" "$x" "$y" "$id" "$((high|3))" "$x" "$y"
}
control() {
    local vk
    printf -v vk '%d' "'$2"
    send "$((208+$1))" 2 "$vk" 0
}

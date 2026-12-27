# Small one-command-at-a-time Marionette client for the disposable comparison
# workstation. Never echo a command, a token, or an arbitrary remote error.
receive_frame() {
    local length
    reply=
    IFS= read -r -t 15 -u 5 -n 7 -d : length || return 1
    [[ $length =~ ^[1-9][0-9]{0,5}$ ]] && (( length <= 262144 )) || return 1
    IFS= read -r -t 45 -u 5 -N "$length" reply
}
command_frame() {
    local request prefix
    serial=$((serial + 1))
    printf -v request '[0,%d,"WebDriver:%s",%s]' "$serial" "$1" "$2"
    printf '%d:%s' "${#request}" "$request" >&5
    prefix="[1,$serial,null,"
    if ! receive_frame || [[ $reply != "$prefix"*']' ]]; then
        printf 'Comparison browser command %d (%s) rejected\n' "$serial" "$1" >&2
        return 1
    fi
}
prepare_page() {
    local name file digest
    hashes='{'
    while read -r digest file; do
        [[ $file == x86_64-*.ppm ]] || continue
        name=${file#x86_64-}
        name=${name%.ppm}
        case $name in
            empty|draft|ime|commit|left|read)
                [[ $digest =~ ^[0-9a-f]{64}$ ]]
                hashes+="\"$name\":\"$digest\"," ;;
        esac
    done <tests/folio/frames.sha256
    hashes="${hashes%,}}"
    page=$(<tests/browser-page.js)
    # JSON-escape the script without sending any user data to a subprocess.
    page+=$'\nverifyPage(...Array.from(arguments).slice(0,4)).then(arguments[4], () => arguments[4]("failed-script-"));'
    page=${page//\\/\\\\}
    page=${page//\"/\\\"}
    page=${page//$'\n'/\\n}
}
page_phase() {
    local request prefix failed
    printf -v request '{"script":"%s","args":["%s","%s","%s",%s]}' "$page" "$1" "$origin" "$2" "$hashes"
    command_frame ExecuteAsyncScript "$request"
    prefix="[1,$serial,null,{\"value\":\""
    [[ $reply == "$prefix"*'"}]' ]]
    value=${reply#"$prefix"}
    value=${value%'"}]'}
    failed='^failed-([a-z]+)-([0-9a-f]{64})?$'
    if [[ $value =~ $failed ]]; then
        printf 'Page failed at %s, last canvas SHA256 %s\n' "${BASH_REMATCH[1]}" "${BASH_REMATCH[2]}" >&2
        return 1
    fi
}
exercise_page() {
    local serial=0 reply page hashes value point actions
    prepare_page
    receive_frame
    [[ $reply == *'"applicationType":"gecko"'* && $reply == *'"marionetteProtocol":3'* ]]
    command_frame NewSession '{"capabilities":{"alwaysMatch":{}}}'
    command_frame Navigate "{\"url\":\"$origin\"}"
    page_phase open "$token"
    unset token
    point='^pointer-([0-9]{1,4})-([0-9]{1,4})$'
    [[ $value =~ $point ]]
    printf -v actions '{"actions":[{"type":"pointer","id":"mouse","parameters":{"pointerType":"mouse"},"actions":[{"type":"pointerMove","duration":80,"origin":"viewport","x":%d,"y":%d},{"type":"pointerDown","button":0},{"type":"pointerUp","button":0}]}]}' \
        "${BASH_REMATCH[1]}" "${BASH_REMATCH[2]}"
    command_frame PerformActions "$actions"
    page_phase read ''
    [[ $value == verified ]]
    command_frame DeleteSession '{}'
}

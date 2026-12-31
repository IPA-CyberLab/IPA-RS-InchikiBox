# Execute two isolated commands decoded from the scoped manifests. The
# administrator opens the RDP bridges only in the optional transport test.
set -euo pipefail
source tools/workspace-env
umask 077
export LC_ALL=C.UTF-8
[[ $# == 0 || ( $# == 1 && $1 == --rdp ) ]]
rdp=$#
if ((rdp)); then tools/rdp-node verify; fi
tools/preflight build/inchiki build/seat build/dirunit
base=$(mktemp -d build/tmp/"$project".XXXXXXXX)
cleanup() {
    local child
    for child in $(jobs -pr); do kill "$child" 2>/dev/null || :; done
    wait || :
    find "$base" -depth -delete
}
trap cleanup EXIT
image=registry.invalid/apps@sha256:$(sha256sum build/oci/index.json | cut -d' ' -f1)
source tests/pod-command.sh
source tests/remote-helper.sh
source tests/pod-workspace.sh
session=desk
basis=frames
if [[ $profile == desk720 ]]; then
    session=desk720
    basis=frames720
    viewer_layout=--workspace-720
    viewer_bytes=2211856
fi
declare -A expected seats exports
while read -r digest path; do expected[$path]=$digest; done <"tests/$project/$basis.sha256"
if [[ $profile == meter ]]; then
    while read -r digest path; do expected[dev$path]=$digest; done < <(
        cat tests/devmeter/{steps,resume}.sha256)
elif [[ $profile == inventory ]]; then
    while read -r digest path; do expected[$path]=$digest; done <tests/inventory/steps.sha256
fi
plan() { tools/tenant-plan "$1" "$session" "${@:2}"; }
fixtures() {
    local app cpu key ext source=$dir/pe
    if [[ $project == appdesk || $profile == meter || $profile == inventory ]]; then source=$dir/source; mkdir "$source"; fi
    plan "$owner" fixtures "$profile" >"$dir/apps"
    if [[ $profile == desk720 ]]; then plan "$owner" fixtures desk | cmp "$dir/apps" -; fi
    grep -Fxq 'immutable: true' "$dir/apps"
    grep -Fxq "  namespace: ib-4-$owner-$session" "$dir/apps"
    [[ $(grep -Ec '^  .*\.(exe|sys): ' "$dir/apps") -eq $(($# * 2)) ]]
    for app in "$@"; do
        (cd "tests/$app" && sha256sum --strict --quiet -c SHA256SUMS)
        ext=exe
        if [[ $app == livedriver || $app == nodedriver ]]; then ext=sys; fi
        for cpu in x86_64 aarch64; do
            key="$app-$cpu.$ext"
            if (( $# == 1 )); then key="$cpu.$ext"; fi
            grep -F "  $key: " "$dir/apps" | cut -d'"' -f2 | base64 -d >"$source/$key"
            cmp "tests/$app/$cpu.$ext" "$source/$key"
        done
    done
}
# Compare all declared projections before materializing them as regular files.
project_items() {
    local count=$1 key alias
    [[ $(grep -cx '        items:' "$dir/pod") == 1 ]]
    [[ $(grep -c '^          - {key:' "$dir/pod") == "$count" ]]
    sed -nE 's/^          - \{key: ([a-z0-9_-]+\.(exe|sys)), path: ([A-Za-z]+\.(exe|sys))\}$/\1 \3/p' \
        "$dir/pod" >"$dir/items"
    cmp "$dir/items" -
    if [[ $arch == any ]]; then
        while read -r key alias; do cp "$dir/source/$key" "$dir/pe/$alias"; done <"$dir/items"
        [[ $(find "$dir/pe" -mindepth 1 | wc -l) == "$count" ]]
    fi
}
manifest() {
    local target=$1 phase=$2 variant=$3 arch=$4 a=x86_64 b=aarch64
    if [[ $variant == "$profile-reverse" ]]; then a=aarch64 b=x86_64; fi
    plan "$target" pod "$image" "$arch" "$phase" "$variant" >"$dir/pod"
    grep -Fxq "  namespace: ib-4-$target-$session" "$dir/pod"
    grep -Fxq "        name: \"$(awk '$1=="name:"{print $2}' "$dir/apps")\"" "$dir/pod"
    if [[ $profile == desk720 ]]; then
        grep -Fxq '          command: ["/seat", "--workspace-720", "ready", "/exchange/private"]' "$dir/pod"
    fi
    read_command private-socket seat
    cmp <(printf '%s\0' build/seat prepare "$dir/exchange") <(printf '%s\0' "${command[@]}")
    if [[ $phase != resume ]]; then
        read_command provision-state inchiki
        cmp <(printf '%s\0' build/inchiki --state-scope "$target/$session" --create-state "$dir/data/desktop.ibs") \
            <(printf '%s\0' "${command[@]}")
    fi
    read_command runtime seat
    check_application "$a" "$b"
}
# Compare all limits, mounts, probes and identities against a four-window
# plan after checking the command and ConfigMap projection independently.
strip_apps() {
    sed -e 's/"--workspace-720", "ready"/"--workspace", "ready"/' \
        -e '/^      command: .*"--interactive",/,/desktop.ibs"\]/d' \
        -e '/^        items:$/d' -e '/^          - {key: .*\.\(exe\|sys\), path: .*\.\(exe\|sys\)}$/d' \
        -e 's/name: "inchiki-[a-z]*-[a-f0-9]*"/name: "apps"/'
}
prepare() {
    local dir=$base/$owner phase arch variant
    mkdir "$dir" "$dir/data" "$dir/pe"
    mkfifo "$dir/ready" "$dir/input" "$dir/output"
    fixtures "${apps[@]}"
    if [[ $owner == east ]]; then
        for phase in new resume ephemeral; do
            for arch in any aarch64 x86_64; do
                plan east pod "$image" "$arch" "$phase" sticky | strip_apps >"$dir/expected"
                for variant in "$profile" "$profile-reverse"; do
                    manifest east "$phase" "$variant" "$arch"
                    strip_apps <"$dir/pod" | cmp "$dir/expected" -
                done
            done
        done
    fi
}
step() { read_command "$@"; "${command[@]}"; }
start_session() {
    local dir=$base/$owner peer=west variant=$profile link ready rc
    if [[ $owner == west ]]; then peer=east; fi
    mkdir -m2770 "$dir/exchange"
    if [[ $phase == resume ]]; then
        variant=$profile-reverse
        # Supply this volume to a launch under its peer's scope. It must
        # fail before any input is accepted and without updating the file.
        sha256sum "$dir/data/desktop.ibs" >"$dir/before"
        manifest "$peer" resume "$variant" any
        step private-socket seat
        read_command runtime seat
        rc=0
        timeout 8 "${command[@]}" >"$dir/leak" 2>"$dir/reason" || rc=$?
        [[ $rc == 255 && ! -s $dir/leak ]]
        grep -Fq 'state scope mismatch' "$dir/reason"
        sha256sum -c --quiet "$dir/before"
        rmdir "$dir/exchange/private"
    fi
    manifest "$owner" "$phase" "$variant" any
    step private-socket seat
    if [[ $phase == new ]]; then step provision-state inchiki; fi
    if [[ $profile == traffic ]]; then sha256sum "$dir/data/desktop.ibs" >"$dir/baseline"; fi
    read_command runtime seat
    build/seat --notify "${command[@]:1}" >"$dir/ready" &
    seats[$owner]=$!
    read -r -t 15 ready <"$dir/ready"
    [[ $ready == R ]]
    build/seat "$viewer_layout" ready "$dir/exchange/private"
    if ((rdp)); then
        link=$(tools/rdp-link prepare)
        printf '%s\n' "$link" >"$dir/link"
        build/seat "$viewer_layout" export "$dir/exchange/private" <"$link/keys" >"$link/pixels" &
        exports[$owner]=$!
    fi
}
finish_session() {
    local dir=$base/$owner
    if ((rdp)); then
        wait "${exports[$owner]}"
        [[ ! -e $(cat "$dir/link") ]]
    fi
    wait "${seats[$owner]}"
    rmdir "$dir/exchange/private" "$dir/exchange"
    if [[ $profile == traffic ]]; then
        sha256sum -c --quiet "$dir/baseline"
        build/dirunit --state-scope "$owner/$session" NoFiles "$dir/data/desktop.ibs"
        return
    fi
    local check="${checker}${owner^}"
    if [[ $profile == meter ]]; then check=Meter${meter_values[$owner]}; fi
    if [[ $profile == inventory ]]; then check=Node${unit_values[$owner]}; fi
    build/dirunit --state-scope "$owner/$session" "$check" "$dir/data/desktop.ibs"
}
for owner in east west; do prepare; done
for phase in new resume; do
    for owner in east west; do start_session; done
    if ((rdp)); then
        timeout 90 env -i PATH=/usr/bin:/bin TMPDIR="$TMPDIR" TMP="$TMPDIR" TEMP="$TMPDIR" HOME="$TMPDIR" \
            build/rdp-node/node --no-global-search-paths --no-addons tests/rdp/pair.cjs "$base" "$phase" "$profile"
    else
        # Check both sessions before reattaching to either one.
        for owner in east west; do open_note; done
        for owner in east west; do paste_note; done
    fi
    for owner in east west; do finish_session; done
    if [[ $phase == resume ]]; then
        echo "Two $profile plans reopened (RDP=$rdp), opposite volumes denied and all guest ISAs swapped"
    elif [[ $profile == traffic ]]; then
        echo "Two traffic plans verified independent counters and unchanged disks (RDP=$rdp)"
    else
        echo "Two $profile plans saved independent state (RDP=$rdp)"
    fi
done

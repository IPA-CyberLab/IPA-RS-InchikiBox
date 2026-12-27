# Shared lifecycle for two sessions with identical PE images, window classes,
# file names and HTTP origins. A barrier fails if either session misses a phase.
source tools/workspace-env
export LC_ALL=C.UTF-8
tools/preflight build/inchiki build/seat build/web-test build/dirunit
[[ $# -le 1 ]]
program=${1:-tests/$suite}
# Form variants share the same pixels and volume checks. Pin every
# staged pair to the original suite unless using a known local variant.
fixture=tests/$suite
if [[ $suite == form ]]; then
    case $program in
        tests/formnav|tests/formdlg|tests/formmodal) fixture=$program ;;
    esac
fi
manifest=$PWD/$fixture/SHA256SUMS
(cd "$program" && sha256sum -c --quiet "$manifest")
checks=tests/$suite/tenants.sha256
declare -A expected
while read -r digest path; do expected[$path]=$digest; done <"$checks"
source tests/remote-helper.sh
source tests/panels/exercise.sh
source tests/$suite/exercise.sh
layout=--workspace
options=()
base=$(mktemp -d)
stop_jobs() {
    local child
    for child in $(jobs -pr); do kill "$child" 2>/dev/null || :; done
}
trap 'stop_jobs; rm -rf "$base"' EXIT
mkdir -p build/folio-check
mkdir -m700 "$base/$first" "$base/$second"
mkfifo "$base/$first.sync" "$base/$second.sync"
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
visit() {
    if [[ $suite == kanban ]]; then
        if [[ $left == x86_64 ]]; then layout_quartet forward; else layout_quartet reverse; fi
    fi
    start "$peer"
}
tenant() {
    trap stop_jobs EXIT
    trap 'exit 143' TERM HUP INT
    local mode=$1 dir="$base/$1" host="$base/$1" peer="$base/$2" volume="$base/$1.vol"
    local left=$3 right=$4
    exec 4<>"$dir.sync" 5<>"$peer.sync"
    build/inchiki --create-state "$volume"
    visit
    expect_frame empty
    first_visit "$mode"
    stop
    build/dirunit "${mode^}" "$volume"
    # Reverse process order on the next visit, keeping both seats live.
    left=$4
    right=$3
    visit
    expect_frame restart
    second_visit "$mode"
    stop
    build/dirunit "${mode^}" "$volume"
}
tenant "$first" "$second" x86_64 aarch64 &
one=$!
tenant "$second" "$first" aarch64 x86_64 &
two=$!
# Reap both viewers and sessions before removing sockets and volumes,
# including when just one peer has failed an assertion.
pair_status=0
wait "$one" || pair_status=$?
wait "$two" || pair_status=$?
if ((pair_status)); then exit "$pair_status"; fi
if build/dirunit "${first^}" "$base/$second.vol" || build/dirunit "${second^}" "$base/$first.vol"; then
    echo "volume checker failed to distinguish two same-length $suite records" >&2
    exit 1
fi
(cd build/folio-check && sha256sum -c --quiet "../../$checks")

# Only sourced for an explicitly requested comparison on an isolated machine.
# No driver is installed. Use the browser's own content-only control channel.
source tests/browser-wire.sh
compare_browser() {
    local LC_ALL=C
    local work=$dir/client launcher=$PWD/build/client-policy
    local code control pid ready=0 token
    [[ $EUID != 0 && $dir == "$PWD/build/tmp/"* ]] || return 1
    tools/client-basis --verify
    tools/preflight "$launcher" /usr/lib/firefox/firefox
    control=$((24000 + RANDOM))
    if (( control == port )); then control=$((control + 1)); fi
    mkdir -m700 "$work" "$work/profile" "$work/runtime"
    touch "$dir/sentinel" "$work/private"
    (
        cd "$work"
        "$launcher" --verify "$port" "$control"
    )
    cat >"$work/profile/user.js" <<PREFS
user_pref("marionette.port", $control);
user_pref("browser.shell.checkDefaultBrowser", false);
user_pref("browser.startup.homepage", "about:blank");
user_pref("browser.startup.page", 0);
user_pref("browser.aboutwelcome.enabled", false);
user_pref("browser.startup.firstrunSkipsHomepage", true);
user_pref("browser.newtabpage.enabled", false);
user_pref("browser.newtabpage.activity-stream.feeds.telemetry", false);
user_pref("browser.newtabpage.activity-stream.telemetry", false);
user_pref("datareporting.policy.dataSubmissionEnabled", false);
user_pref("datareporting.healthreport.uploadEnabled", false);
user_pref("toolkit.telemetry.enabled", false);
user_pref("app.normandy.enabled", false);
user_pref("network.captive-portal-service.enabled", false);
user_pref("network.connectivity-service.enabled", false);
user_pref("network.dns.disablePrefetch", true);
user_pref("network.prefetch-next", false);
user_pref("network.http.speculative-parallel-limit", 0);
user_pref("network.trr.mode", 5);
user_pref("signon.rememberSignons", false);
PREFS
    (
        cd "$work"
        umask 077
        exec env -i HOME="$work" PATH=/usr/bin:/bin LANG=C.UTF-8 \
            TMPDIR="$work" TMP="$work" TEMP="$work" XDG_CACHE_HOME="$work/cache" \
            XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data" XDG_RUNTIME_DIR="$work/runtime" \
            XDG_STATE_HOME="$work/state" MOZ_CRASHREPORTER_DISABLE=1 MOZ_HEADLESS_WIDTH=1280 \
            MOZ_HEADLESS_HEIGHT=960 "$launcher" --compare "$port" "$control"
    ) 3>&- 6<&- 9>&- </dev/null >"$work/browser.log" 2>&1 &
    pid=$!
    # Check that our instance started. Do not contact a pre-existing service.
    for _ in {1..200}; do
        if grep -Eq "Marionette.*Listening on port $control([^0-9]|$)" "$work/browser.log"; then
            ready=1
            break
        fi
        kill -0 "$pid" 2>/dev/null || break
        sleep 0.1
    done
    if (( !ready )); then
        code=0
        if ! kill -0 "$pid" 2>/dev/null; then wait "$pid" || code=$?; fi
        printf 'Comparison client could not start under the required policy (exit %d)\n' "$code" >&2
        return 1
    fi
    # No credentials in argv, environment, the URL, profile or report.
    exec 5<>"/dev/tcp/127.0.0.1/$control"
    IFS= read -r token <&6
    exec 6<&-
    [[ $token =~ ^[0-9a-f]{32}$ ]]
    exercise_page
    exec 5>&-
    kill "$pid" 2>/dev/null || true
    wait "$pid" || [[ $? == 143 ]]
}

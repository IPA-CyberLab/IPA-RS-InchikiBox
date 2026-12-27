# Both windows have fixed coordinates even when the launch order is swapped.
tray_click() {
    gesture 2 "$1" "$2" 3 "$1" "$2"
    expect_frame "$3"
}
exercise_tray() {
    tray_click 396 320 missing
    tray_click 86 320 all
    tray_click 156 320 clear
    tray_click 100 129 first
    send 0 35       # End, scroll to 08
    expect_frame end
    send 208 1 38 0 # Shift+Up, select 07 and 08
    expect_frame pair
    send 1 13
    expect_frame stored
    tray_click 655 129 preview
    printf '\376' >&7
    expect_frame preview
    gesture 2 123 128 1 123 184
    expect_frame drag
    gesture 3 123 184
    expect_frame three
    tray_click 394 319 batch
    tray_click 655 156 delivery
    tray_click 889 321 returned
    tray_click 236 319 reload
    tray_click 118 185 picked
    send 1 116 # F5 with a selection
    expect_frame reloaded
}
setup_tray() {
    options=(--dll "tests/tray/$left/IBCatalog.dll" --peer-dll "tests/tray/$right/IBCatalog.dll")
    if (( tray_installed )); then
        (cd tests/traysetup && sha256sum -c SHA256SUMS)
        local -A folder=([x86_64]=仕分け64 [aarch64]=仕分けARM)
        local -A launch=([x86_64]=--launch-x64 [aarch64]=--launch-arm64)
        build/inchiki --state "$volume" --args "${launch[$right]}" \
            --peer-image-dir "${folder[$right]}" --peer-dll "tests/tray/$right/IBCatalog.dll" \
            --volume-child "tests/traysetup/$left.exe" "tests/tray/$right.exe"
        options+=(--installed --image-dir "${folder[$left]}" --peer-image-dir "${folder[$right]}")
    else
        build/inchiki --state "$volume" --dll "tests/tray/$left/IBCatalog.dll" \
            --args --prepare "tests/tray/$left.exe"
    fi
    inspect_tray Returned
}
inspect_tray() {
    if (( tray_installed )); then
        # Uninstall from a separate snapshot to verify both the image
        # identities and all surviving documents after every shutdown.
        cp "$volume" "$volume.check"
        build/inchiki --state "$volume.check" --args --remove "tests/traysetup/$right.exe"
        build/dirunit "$1" "$volume.check"
    else
        build/dirunit "$1" "$volume"
    fi
}

# Sourced by tests/install-requirements. The only non-test process in the
# installation is our normal session's own service host.
package=msilocalized
job_suite=msiargs
queries=msilocalized
author=--service-labels
title=Labels
has_args=0
approved=()
line='--label "日本 Offline"'
other_line='--label "日本 offline"'
mark=
if [[ $1 == --service-command ]]; then
    package=msicommand
    job_suite=msicommand
    queries=msiline
    author=--service-command
    title=Command
    has_args=1
    approved=(--approve-service-args "$line")
    mark=L
fi
for suite in tests/"$queries" tests/"$job_suite" tests/scjpdepend; do
    (cd "$suite" && sha256sum --strict --quiet -c SHA256SUMS)
done
if [[ ! -e build/$package/PACKAGES.sha256 ]]; then tools/author-msi "$author"; fi
cmp "tests/$package/PACKAGES.sha256" "build/$package/PACKAGES.sha256"
(cd "build/$package" && sha256sum --strict --quiet -c PACKAGES.sha256)
label='"InchikiBox Service '"$title"'" IBoxTest-F64A19D5 GuestApp\job.exe'
fields='display=16-formatted group=0 deps=other,other,other,other/end'
fields+=" account=0 password=0 args=$has_args description=36-formatted control-args=1"
for cpu in x86_64 aarch64; do
    other=x86_64
    if [[ $cpu == x86_64 ]]; then other=aarch64; fi
    job=tests/$job_suite/$cpu/job.exe
    n=$(stat -c%s "$job")
    read -r hash _ < <(sha256sum "$job")
    cp "build/$package/$cpu/Files.msi" "$dir/source"
    # Keep CFB lengths fixed and the service PE unchanged.
    sed 's/\[CALL\]-f64a19d5/[CALL]-a64a19d5/' "$dir/source" >"$dir/different"
    sed 's/\[Caption\] v/[Caption} v/' "$dir/source" >"$dir/description"
    sed 's/Dnscache/NoSuch01/' "$dir/source" >"$dir/missing"
    sed 's/Dnscache/IPHLPSVC/' "$dir/source" >"$dir/duplicate"
    sed 's/\[DNS\]\[~\]/[DNS][?]/' "$dir/source" >"$dir/format"
    chmod 0400 "$dir"/{source,different,description,missing,duplicate,format}
    for installer in x86_64 aarch64; do
        check 0 "$fields" --msi-media "$dir/source" "tests/msisvcfields/$installer.exe"
        check 0 '' "${opts[@]}" --create-state "$dir/volume"
        initial=$(sha256sum <"$dir/volume")
        setup=(--process-image-dir 3 GuestApp --install-start-service)
        host=guest/system/$installer.exe
        watch=tests/scsetupnotice/$cpu.exe
        # Both presence and case are significant. No commit, callback or
        # service entry point is allowed on an approval mismatch.
        check 1 F "${state[@]}" --msi-media "$dir/source" --approve-service-args "$other_line" \
            "${setup[@]}" "$watch" "$host" "$job"
        [[ $(sha256sum <"$dir/volume") == "$initial" ]]
        if ((has_args)); then
            check 1 F "${state[@]}" --msi-media "$dir/source" "${setup[@]}" "$watch" "$host" "$job"
            [[ $(sha256sum <"$dir/volume") == "$initial" ]]
            setup=("${approved[@]}" "${setup[@]}")
        fi
        for bad in different description missing duplicate format; do
            if cmp -s "$dir/source" "$dir/$bad"; then exit 1; fi
            check 1 F "${state[@]}" --msi-media "$dir/$bad" "${setup[@]}" "$watch" "$host" "$job"
            [[ $(sha256sum <"$dir/volume") == "$initial" ]]
        done
        check 0 'matches=0 installed=0 service-error=1060 file-error=3' \
            "${inspect[@]}" --args "$label" "tests/installstate/$other.exe"
        # D [L] A R before the controller's creation notice C, then P S X.
        check 0 "D${mark}ARCPSX" "${state[@]}" --msi-media "$dir/source" "${setup[@]}" "$watch" "$host" "$job"
        after=$(sha256sum <"$dir/volume")
        check 0 "matches=1 installed=1 service-state=1 bytes=$n sha256=$hash" \
            "${inspect[@]}" --args "$label" "tests/installstate/$other.exe"
        boot=(--process-image-dir 3 GuestApp --args running --boot-network-service
              "tests/$queries/$other.exe" "guest/network/$installer.exe" "$job")
        check 255 '' "${state[@]}" --approve-service-args "$other_line" "${boot[@]}"
        grep -Fq 'registered service arguments do not match launcher' "$dir/log"
        if ((has_args)); then
            check 255 '' "${state[@]}" "${boot[@]}"
            grep -Fq 'registered service arguments do not match launcher' "$dir/log"
        fi
        for reader in x86_64 aarch64; do
            client=tests/$queries/$reader.exe
            check 0 S "${state[@]}" "$client"
            check 0 S "${state[@]}" --args stored --system-services "tests/scjpdepend/$reader.exe" "$host"
            check 0 "D${mark}BRRPSX" "${state[@]}" "${approved[@]}" --process-image-dir 3 GuestApp --args running \
                --boot-network-service "$client" "guest/network/$installer.exe" "$job"
            check 0 "D${mark}BRYPSX" "${state[@]}" "${approved[@]}" --process-image-dir 3 GuestApp --args running \
                --boot-network-service "tests/scjpdepend/$reader.exe" "guest/network/$installer.exe" "$job"
        done
        [[ $(sha256sum <"$dir/volume") == "$after" ]]
        unlink "$dir/volume"
        echo "MSI $package service=$cpu installer=$installer A/W names, CP932, prerequisites, one notice and reboot"
    done
    for file in source different description missing duplicate format; do unlink "$dir/$file"; done
done

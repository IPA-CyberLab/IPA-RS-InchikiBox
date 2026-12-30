# Only quoted string arrays emitted by this generator are accepted.
# Never execute the manifest as a shell command.
read_command() {
    local field
    command=()
    while IFS= read -r field; do
        case $field in
            /seat) field=build/seat ;;
            /inchiki) field=build/inchiki ;;
            /pe/*|/setup/*|/input.msi|/stage|/stage/*|/data/*|/exchange|/exchange/private) field=$dir$field ;;
            /fonts/IB16.ibf) field=fonts/IB16.ibf ;;
            /*) exit 1 ;;
        esac
        command+=("$field")
    done < <(awk -v key="$1" '
        /^    - name: / {on=($3==key)}
        on && /^      command: / {printing=1}
        printing {print; if (/\]$/) exit}
    ' "$dir/pod" | grep -oE '"[^"]+"' | tr -d '"')
    [[ ${command[0]} == "build/$2" ]]
}

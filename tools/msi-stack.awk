# clang 18 -fstack-usage. This is a sum of selected host frames,
# not a claim about the total stack, recursion, guest pages or RSS.
BEGIN {
    FS = "\t"
    count = split("boot gateway installer_api msi_action_api msi_run_install msi_execute_actions msi_session_action", path, " ")
    for (i = 1; i <= count; i++) watched[path[i]] = 1
}
{
    sub(/^.*:/, "", $1)
    if (!($1 in watched)) next
    if (seen[$1]++ || NF != 3 || $2 !~ /^[0-9]+$/ || $3 != "static") {
        print "Invalid, duplicate or dynamic stack record for " $1
        bad = 1
    }
    sum += $2
}
END {
    for (i = 1; i <= count; i++)
        if (!seen[path[i]]) {
            print "Missing stack record for " path[i]
            bad = 1
        }
    if (bad) exit 1
    printf "MSI host frames=%d bytes=%d limit=65536\n", count, sum
    if (sum > 65536) exit 1
}

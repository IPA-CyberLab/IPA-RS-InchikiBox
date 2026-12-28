# Auxiliary NTFS runs only. Last close removes speculative capacity.
# Compare every non-allocation field, including padding, without rewriting
# the logged record. The target comparison still requires an exact match.
function Test-InchikiGrowth {
    param([string]$Name, [string]$Expected, [string]$Report, [switch]$ServerTrace)
    if ($Report -cnotmatch '^[0-9]+( [0-9]+){95}$' -or
        $Expected -cnotmatch '^[0-9]+( [0-9]+){95}$') { return $false }
    [long[]]$values = $Report.Split(' ')
    [long[]]$want = $Expected.Split(' ')
    $used = $want[95]
    if ($used -ne $values[95]) { return $false }
    if ($Name -cmatch '^ru[a-z]+$') {
        # Each independent rewrite has five live samples of one allocation,
        # including FlushFileBuffers and the surviving handle. A sixth
        # sample after reopening is fixed. Never modify the sixth sample.
        if ($used -notin 60,84) { return $false }
        for ($i = 0; $i -lt $used; $i += 12) {
            if ($values[$i] -eq $want[$i]) { continue }
            $minimum = 4096 * [math]::Ceiling($want[$i+1] / 4096)
            if ($want[$i] -le $minimum -or $values[$i] -ne $minimum) { return $false }
            for ($j = $i; $j -lt $i+10; $j += 2) {
                if ($want[$j] -ne $want[$i] -or $values[$j] -ne $minimum) { return $false }
            }
            for ($j = $i; $j -lt $i+10; $j += 2) { $want[$j] = $minimum }
        }
        return ($want -join ' ') -ceq $Report
    }
    # One complete additional preallocation sequence on auxiliary x64
    # Server NTFS. Do not make 23 clusters a general growth prediction.
    # Both handles and the surviving handle must match the same sequence.
    if ($ServerTrace -and $Name -ceq 'rwbig' -and $used -eq 46) {
        [long[]]$alternate = $want.Clone()
        $clusters = @(2,4,12,12,12,12,23)
        for ($i = 0; $i -lt $clusters.Count; $i++) {
            $alternate[6*$i] = $alternate[6*$i+2] = 4096 * $clusters[$i]
        }
        $alternate[42] = $alternate[36]
        if (($alternate -join ' ') -ceq $Report) { return $true }
    }
    $split = $Name -cmatch '^rk[jd][a-z]+[ab]$'
    $reserved = $Name -in 'rwlength','rwhold'
    $start = if ($reserved) { 5 } else { 0 }
    $step = 6
    $groups = 1
    if ($split) {
        if ($used -ne 42) { return $false }
        $step = 2
        $groups = 3
        $rows = 6
    } else {
        if ($Name -notin 'rwbase','rwbig','rwsmall','rwrandom','rwsteps','rwlength','rwhold',
            'rwpeer','rwsecond','rwoffset','rwjump','rwswap','rwshift') { return $false }
        if (($used - $start) -notin 46,76) { return $false }
        $rows = ($used - $start - 4) / 6
    }
    for ($g = 0; $g -lt $groups; $g++) {
        $old = if ($reserved) { 3 } else { 0 }
        $quantum = @(1,1)
        for ($i = 0; $i -lt $rows; $i++) {
            $j = $start + 14*$g + $step*$i
            # Resident streams have a separate, exact 8-byte rule.
            if ($want[$j] -lt 4096) { continue }
            if ($i -and $want[$j-$step+1] -and $want[$j-$step] -lt 4096) { $old = 1 }
            if ($Name -eq 'rwsecond' -and $i -eq 1) { $quantum = @(1,1) }
            $handle = 0
            if ($Name -in 'rwswap','rwshift') { $handle = $i % 2 }
            if ($Name -eq 'rwpeer' -and $i) { $handle = 1 }
            $q = $quantum[$handle]
            $required = [math]::Ceiling($want[$j+1] / 4096)
            $actual = $values[$j] / 4096
            if ($required -le $old) {
                if ($actual -ne $old) { return $false }
            } else {
                # Permit one of two exact results for this extension:
                # the required clusters or the measured growth estimate.
                $estimate = ([math]::Ceiling($old / $q) + $required - $old) * $q
                if ($actual -ne $required -and $actual -ne $estimate) { return $false }
                $quantum[$handle] = [math]::Min(16, 2 * $q)
            }
            $old = $actual
            $want[$j] = $values[$j]
            if (!$split) { $want[$j+2] = $values[$j] }
        }
        if (!$split) { $want[$used-4] = $old * 4096 }
    }
    return ($want -join ' ') -ceq $Report
}

function Confirm-InchikiGrowthSamples {
    param([hashtable]$Traces)
    $samples = 0
    foreach ($line in Get-Content "$PSScriptRoot/growth-samples.tsv") {
        $job,$machine,$name,$digest,$record = $line.Split([char]9)
        if ($job -cnotmatch '^[0-9]+$' -or $machine -notin 'x86_64','aarch64' -or
            $digest -cnotmatch '^[0-9a-f]{64}$' -or
            (Get-Content "$PSScriptRoot/$name/SHA256SUMS") -cnotcontains "$digest  $machine.exe") {
            throw "Unknown allocation sample $job $name"
        }
        $baseline = if ($Traces.ContainsKey($name)) { $Traces[$name] }
            else { Get-Content "$PSScriptRoot/$name/observed.txt" }
        $serverTrace = $machine -ceq 'x86_64'
        if ($job -ceq '161909600305' -and (Test-InchikiGrowth $name $baseline $record)) {
            throw "Server-specific sample accepted without server scope"
        }
        if ($baseline -ceq $record -or !(Test-InchikiGrowth $name $baseline $record -ServerTrace:$serverTrace)) {
            throw "Allocation sample rejected $job $name"
        }
        # Corrupt one field at a time: allocation, EOF, peer, after close,
        # padding and count. Never accept a superficially plausible length.
        $words = $record.Split(' ')
        $end = [int]$words[95]
        $checks = if ($name -ceq 'rwbig') { 0..95 } else { 0,1,2,($end-2),($end-1),94,95 }
        foreach ($at in $checks) {
            $before = $words[$at]
            $words[$at] = [string]([long]$before + 1)
            if (Test-InchikiGrowth $name $baseline ($words -join ' ') -ServerTrace:$serverTrace) {
                throw "Invalid allocation sample accepted $job $name field $at"
            }
            $words[$at] = $before
        }
        $samples++
    }
    if ($samples -ne 28) { throw 'Missing growth samples' }
    Write-Host "Verified $samples varying allocation traces and negative controls"
}

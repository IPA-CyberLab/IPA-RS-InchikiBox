# The only executable is our original reader. Input is the pinned and
# authenticode-checked MSI kept open by installer-signature.ps1.
function Test-InchikiBinaryStreams([string]$Machine, [string]$MediaPath, [switch]$CompareRevocation,
    [switch]$UtilityOnly, [switch]$FilePolicy) {
    $guest = switch ($Machine) {
        'amd64' { 'x86_64' }
        'arm64' { 'aarch64' }
        default { throw 'Unknown guest architecture' }
    }
    $fileName = "$guest.exe"
    $reader = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot $fileName)).Path
    $hash = (Get-FileHash -LiteralPath $reader -Algorithm SHA256).Hash.ToLowerInvariant()
    $manifest = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'SHA256SUMS')
    if ($manifest -cnotcontains "$hash  $fileName") { throw 'Unknown reader identity' }
    $measures = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'streams.txt')
    $util = if ($Machine -ceq 'amd64') { 'Wix4UtilCA_X64' } else { 'Wix4UtilCA_A64' }
    $names = @($util)
    if (!$UtilityOnly) { $names = @('TSCA', $util) }
    $profiles = @(Get-NetFirewallProfile -PolicyStore ActiveStore)
    if (!$profiles.Count -or ($profiles | Where-Object Enabled -ne True)) {
        throw 'The reference host must enforce the Windows Firewall'
    }
    $rules = @()
    try {
        foreach ($direction in 'Outbound','Inbound') {
            $rule = New-NetFirewallRule -DisplayName "Inchiki MSI check $direction $fileName" -Direction $direction -Program $reader -Action Block -Profile Any
            $rules += $rule
            $active = Get-NetFirewallRule -PolicyStore ActiveStore -Name $rule.Name
            if ($active.Enabled -ne 'True' -or $active.Action -ne 'Block' -or
                $active.Direction -ne $direction) { throw 'MSI reader firewall policy' }
        }
        foreach ($key in $names) {
            $process = [Diagnostics.Process]::new()
            try {
                $start = $process.StartInfo
                $start.FileName = $reader
                $start.WorkingDirectory = $PSScriptRoot
                $start.UseShellExecute = $false
                $start.RedirectStandardOutput = $true
                $start.RedirectStandardError = $true
                $start.RedirectStandardInput = $true
                $start.ArgumentList.Add($key)
                $start.ArgumentList.Add($MediaPath)
                if (!$process.Start()) { throw 'Cannot start the MSI reader' }
                $process.StandardInput.Close()
                if (!$process.WaitForExit(30000)) {
                    $process.Kill()
                    throw 'Timeout checking the Binary table'
                }
                $actual = $process.StandardOutput.ReadToEnd()
                if ($process.ExitCode -ne 0 -or $process.StandardError.ReadToEnd() -or
                    $actual -cnotmatch '\A[1-9][0-9]{0,7} [a-f0-9]{64}\z') {
                    throw "MSI reader failed cpu=$Machine key=$key exit=$($process.ExitCode)"
                }
                if ($measures -cnotcontains "$Machine $key $actual") {
                    throw "MSI stream mismatch cpu=$Machine key=$key result=$actual"
                }
                Write-Host "MSI Binary cpu=$Machine reader=$hash key=$key size_sha256=$actual dll_executed=False"
                Test-InchikiComponent $MediaPath $Machine $key $actual -CompareRevocation:$CompareRevocation -FilePolicy:$FilePolicy
                if ($env:GITHUB_ACTIONS -eq 'true') {
                    Write-Host "::notice title=MSI Binary::$Machine $key $actual"
                }
            } finally { $process.Dispose() }
        }
    } finally {
        foreach ($rule in $rules) { Remove-NetFirewallRule -Name $rule.Name }
    }
}

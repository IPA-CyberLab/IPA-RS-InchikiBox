# Same ISA on each native Windows runner. Files are created only in a fresh directory.
param([Parameter(Mandatory)][string]$Guest, [ValidateSet("session","clip")][string]$Suite="session")
$folder = Join-Path "$PSScriptRoot/.." $Suite
$ErrorActionPreference = 'Stop'
$rules = @()
$children = @()
$paths = @()
$dir = [IO.Directory]::CreateTempSubdirectory('inchiki-session-')
try {
    $writer = if ($Suite -eq 'clip') { 'pump' } else { 'writer' }
    $reader = if ($Suite -eq 'clip') { 'view' } else { 'reader' }
    foreach ($role in $writer,$reader) {
        $name = "$Guest-$role.exe"
        $path = (Resolve-Path "$folder/$name").Path
        $hash = (Get-FileHash $path -Algorithm SHA256).Hash.ToLowerInvariant()
        if ((Get-Content "$folder/SHA256SUMS") -cnotcontains "$hash  $name") { throw $name }
        foreach ($direction in 'Outbound','Inbound') {
            $rule = New-NetFirewallRule -DisplayName "Inchiki CI $direction $name" -Direction $direction -Program $path -Action Block -Profile Any
            $rules += $rule
            $active = Get-NetFirewallRule -PolicyStore ActiveStore -Name $rule.Name
            if ($active.Enabled -ne 'True' -or $active.Action -ne 'Block') { throw 'firewall' }
        }
        $paths += $path
    }
    foreach ($path in $paths) {
        $children += Start-Process -FilePath $path -WorkingDirectory $dir.FullName -NoNewWindow -PassThru
    }
    $timer = [Diagnostics.Stopwatch]::StartNew()
    do {
        if ($children[0].HasExited -and $children[1].HasExited) { break }
        Start-Sleep -Milliseconds 50
    } while ($timer.ElapsedMilliseconds -lt 6500)
    $codes = ($children | ForEach-Object {
        if ($_.HasExited) { $_.ExitCode } else { 'timeout' }
    }) -join ','
    Write-Host "$Guest $Suite ($writer,$reader) exit=$codes"
    if ($codes -ne '0,0') { throw "$Suite steps $codes" }
    if ($Suite -eq "session") {
        $bytes = [IO.File]::ReadAllBytes((Join-Path $dir.FullName '連絡.bin'))
        if ([Convert]::ToHexString($bytes) -ne 'E5652C67') { throw 'session file data' }
    }
    Write-Host "$Guest $Suite pair passed"
} finally {
    foreach ($p in $children) {
        if (!$p.HasExited) { $p.Kill(); $p.WaitForExit() }
        $p.Dispose()
    }
    foreach ($rule in $rules) { Remove-NetFirewallRule -Name $rule.Name }
    $dir.Delete($true)
}

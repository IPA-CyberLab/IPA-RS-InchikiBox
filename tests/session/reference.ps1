# Use a disposable profile when selecting the clipboard or registry suites.
param([Parameter(Mandatory)][string]$Guest, [ValidateSet("session","clip","registry","regstate","pipes","duplex")][string]$Suite="session")
$folderName = if ($Suite -eq 'regstate') { 'registry' } else { $Suite }
$folder = Join-Path "$PSScriptRoot/.." $folderName
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/../workspace.ps1"
$inchikiPriorTemp = Enter-InchikiWorkspace
try {
$key = 'HKCU:\Software\InchikiBox-F64A19D5'
if ($folderName -eq 'registry' -and (Test-Path -LiteralPath $key)) {
    throw 'Existing registry fixture. Use a fresh profile.'
}
$rules = @()
$children = @()
$paths = @()
$dir = [IO.Directory]::CreateTempSubdirectory('inchiki-session-')
try {
    $writer = if ($Suite -eq 'clip') { 'pump' } else { 'writer' }
    $reader = if ($Suite -eq 'clip') { 'view' } else { 'reader' }
    if ($Suite -eq 'regstate') { $writer = 'seed'; $reader = 'verify' }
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
        if ($Suite -eq 'regstate') {
            $p = $children[-1]
            if (!$p.WaitForExit(5000)) { throw 'registry timeout' }
            if ($p.ExitCode -ne 0) { throw "registry $path step $($p.ExitCode)" }
        }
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
    # The original message-pipe probe made an incorrect assumption about GetNamedPipeInfo.
    $expected = if ($Suite -eq "pipes") { "4,21" } else { "0,0" }
    if ($codes -ne $expected) { throw "$Suite steps $codes" }
    if ($Suite -eq "session") {
        $bytes = [IO.File]::ReadAllBytes((Join-Path $dir.FullName '連絡.bin'))
        if ([Convert]::ToHexString($bytes) -ne 'E5652C67') { throw 'session file data' }
    }
    if ($Suite -eq 'regstate' -and (Test-Path -LiteralPath $key)) {
        throw 'RegDeleteKeyW left the parent key'
    }
    Write-Host "$Guest $Suite expected=$expected observed=$codes"
} finally {
    foreach ($p in $children) {
        if (!$p.HasExited) { $p.Kill(); $p.WaitForExit() }
        $p.Dispose()
    }
    foreach ($rule in $rules) { Remove-NetFirewallRule -Name $rule.Name }
    if ($Suite -eq 'registry' -and (Test-Path -LiteralPath $key)) {
        # Delete only the two keys made by these probes, never another subtree.
        [Microsoft.Win32.Registry]::CurrentUser.DeleteSubKey('Software\InchikiBox-F64A19D5\設定', $false)
        [Microsoft.Win32.Registry]::CurrentUser.DeleteSubKey('Software\InchikiBox-F64A19D5', $false)
    }
    $dir.Delete($true)
}
} finally {
    Exit-InchikiWorkspace $inchikiPriorTemp
}

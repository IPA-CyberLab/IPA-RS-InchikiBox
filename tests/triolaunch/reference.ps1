# This comparison uses the same immutable native PE at all four names.
# All launch targets stay in this unique directory with per-file network blocks.
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/../workspace.ps1"
$previous = Enter-InchikiWorkspace
$stage = $null
$rules = @()
$guards = @()
$process = $null
try {
    $guest = switch ([System.Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString()) {
        'X64' { 'x86_64' }
        'Arm64' { 'aarch64' }
        default { throw 'Unsupported native CPU' }
    }
    $file = Join-Path $PSScriptRoot "$guest.exe"
    $hash = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant()
    if ((Get-Content -LiteralPath (Join-Path $PSScriptRoot 'SHA256SUMS')) -cnotcontains "$hash  $guest.exe") {
        throw 'Launch PE digest mismatch'
    }
    $stage = [IO.Directory]::CreateTempSubdirectory('inchiki-launch-')
    foreach ($name in 'Launch.exe','Blue.exe','Green.exe','Red.exe') {
        $path = Join-Path $stage.FullName $name
        foreach ($direction in 'Outbound','Inbound') {
            $rules += New-NetFirewallRule -DisplayName "Inchiki trio $name $direction" -Direction $direction -Program $path -Action Block -Profile Any
        }
        [IO.File]::Copy($file, $path, $false)
        $guard = [IO.File]::Open($path, 'Open', 'Read', 'Read')
        $guards += $guard
        if ((Get-FileHash -InputStream $guard -Algorithm SHA256).Hash.ToLowerInvariant() -cne $hash) {
            throw 'Launch PE staging mismatch'
        }
    }
    $active = @(Get-NetFirewallRule -PolicyStore ActiveStore -Name $rules.Name)
    if ($active.Count -ne 8 -or
        ($active | Where-Object { $_.Enabled -ne 'True' -or $_.Action -ne 'Block' }) -or
        (Get-NetFirewallProfile -PolicyStore ActiveStore | Where-Object Enabled -ne True)) {
        throw 'Missing process firewall rule'
    }
    $process = Start-Process -FilePath (Join-Path $stage.FullName 'Launch.exe') -WorkingDirectory $stage.FullName -NoNewWindow -PassThru
    if (!$process.WaitForExit(25000)) {
        $process.Kill($true)
        $process.WaitForExit()
        throw 'Deferred launch timeout'
    }
    Write-Host "$guest triolaunch $hash suspended=3 exit=$($process.ExitCode)"
    if ($process.ExitCode -ne 0) { throw "Child launch comparison failed at $($process.ExitCode)" }
} finally {
    if ($process) { $process.Dispose() }
    foreach ($guard in $guards) { $guard.Dispose() }
    try {
        if ($stage) { $stage.Delete($true) }
    } finally {
        try {
            foreach ($rule in $rules) { Remove-NetFirewallRule -Name $rule.Name }
        } finally { Exit-InchikiWorkspace $previous }
    }
}

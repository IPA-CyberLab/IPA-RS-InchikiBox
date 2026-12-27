# Disposable Windows profile. Only the test's private HKCU key and working
# directory may be changed. Both launch paths of the viewer are blocked by
# the exact same firewall rules.
param([Parameter(Mandatory)][ValidateSet('x86_64','aarch64')][string]$Guest)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/../workspace.ps1"
$inchikiPriorTemp = Enter-InchikiWorkspace
try {
$key = 'HKCU:\Software\InchikiBox-Setup-56EF4'
if (Test-Path -LiteralPath $key) { throw 'Setup fixture already exists' }
$hashes = Get-Content "$PSScriptRoot/SHA256SUMS"
$dir = [IO.Directory]::CreateTempSubdirectory('inchiki-install-')
$rules = @()
$paths = @{}
function Invoke-SetupProbe([string]$Name, [int]$Expected) {
    $p = Start-Process -FilePath $paths[$Name] -WorkingDirectory $dir.FullName -NoNewWindow -PassThru
    try {
        if (!$p.WaitForExit(8000)) { $p.Kill($true); throw "timeout $Name" }
        if ($p.ExitCode -ne $Expected) { throw "$Name step $($p.ExitCode) expected $Expected" }
    } finally { $p.Dispose() }
}
try {
    foreach ($name in 'setup','remove','viewer') {
        $relative = "$Guest/$name.exe"
        $path = (Resolve-Path "$PSScriptRoot/$relative").Path
        $hash = (Get-FileHash $path -Algorithm SHA256).Hash.ToLowerInvariant()
        if ($hashes -cnotcontains "$hash  $relative") { throw $relative }
        if ($name -eq 'viewer') {
            $expected = $hash
            $path = Join-Path $dir.FullName 'viewer.exe'
        }
        $paths[$name] = $path
        foreach ($direction in 'Inbound','Outbound') {
            $rule = New-NetFirewallRule -DisplayName "Inchiki setup $name $direction" -Direction $direction -Program $path -Action Block -Profile Any
            $rules += $rule
            if ((Get-NetFirewallRule -PolicyStore ActiveStore -Name $rule.Name).Enabled -ne 'True') { throw 'firewall' }
        }
    }
    Invoke-SetupProbe 'setup' 0
    if ((Get-FileHash $paths['viewer'] -Algorithm SHA256).Hash.ToLowerInvariant() -cne $expected) {
        throw 'installed PE differs'
    }
    if ((Get-ItemPropertyValue -LiteralPath $key -Name '題名') -cne '日本語の試験帳') { throw 'title' }
    Invoke-SetupProbe 'setup' 183
    Invoke-SetupProbe 'viewer' 42
    Invoke-SetupProbe 'viewer' 43
    if ((Get-ItemPropertyValue -LiteralPath $key -Name '起動回数') -ne 3) { throw 'launches' }
    Invoke-SetupProbe 'remove' 0
    if ((Test-Path -LiteralPath $key) -or (Test-Path -LiteralPath $paths['viewer'])) { throw 'removal' }
    Write-Host "$Guest installer viewer=$expected launches=3 removal passed"
} finally {
    foreach ($rule in $rules) { Remove-NetFirewallRule -Name $rule.Name }
    if (Test-Path -LiteralPath $key) {
        [Microsoft.Win32.Registry]::CurrentUser.DeleteSubKey('Software\InchikiBox-Setup-56EF4', $false)
    }
    $dir.Delete($true)
}
} finally {
    Exit-InchikiWorkspace $inchikiPriorTemp
}

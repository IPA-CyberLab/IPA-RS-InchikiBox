# The caller verifies the package digest and installs both firewall rules.
# Only the package runs here. Both installed files are data for comparison.
param([string]$Guest, [string]$Executable)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/../workspace.ps1"
$inchikiPriorTemp = Enter-InchikiWorkspace
try {
$dir = [IO.Directory]::CreateTempSubdirectory('inchiki-package-')
function Invoke-PackageProbe([int]$Expected, [string]$Option = '') {
    $p = [Diagnostics.Process]::new()
    $p.StartInfo.FileName = $Executable
    $p.StartInfo.WorkingDirectory = $dir.FullName
    $p.StartInfo.UseShellExecute = $false
    if ($Option) { $p.StartInfo.ArgumentList.Add($Option) }
    try {
        if (!$p.Start()) { throw 'package start' }
        if (!$p.WaitForExit(8000)) { $p.Kill($true); throw 'package timeout' }
        if ($p.ExitCode -ne $Expected) { throw "package $Option exit=$($p.ExitCode) expected=$Expected" }
    } finally { $p.Dispose() }
}
function Compare-PackageFiles {
    if ($dir.GetFiles().Count -ne 2) { throw 'package count' }
    foreach ($name in 'x86_64.exe','aarch64.exe') {
        $digest = (Get-FileHash (Join-Path $dir.FullName $name) -Algorithm SHA256).Hash.ToLowerInvariant()
        if ((Get-Content "$PSScriptRoot/../folio/SHA256SUMS") -cnotcontains "$digest  $name") {
            throw "package content $name"
        }
        Write-Host "$Guest package installed $name $digest"
    }
}
try {
    $arm = Join-Path $dir.FullName 'aarch64.exe'
    [IO.File]::WriteAllBytes($arm, [byte[]]@(17))
    Invoke-PackageProbe 80
    if ($dir.GetFiles().Count -ne 1 -or [IO.File]::ReadAllBytes($arm).Length -ne 1 -or
        [IO.File]::ReadAllBytes($arm)[0] -ne 17) { throw 'package rollback' }
    [IO.File]::Delete($arm)
    Invoke-PackageProbe 9 '--unknown'
    Invoke-PackageProbe 5 '--remove'
    Invoke-PackageProbe 0
    Invoke-PackageProbe 80
    Compare-PackageFiles
    $bytes = [IO.File]::ReadAllBytes($arm)
    $bytes[-1] = $bytes[-1] -bxor 1
    [IO.File]::WriteAllBytes($arm, $bytes)
    Invoke-PackageProbe 5 '--remove'
    if ($dir.GetFiles().Count -ne 2) { throw 'package modified removal' }
    $bytes[-1] = $bytes[-1] -bxor 1
    [IO.File]::WriteAllBytes($arm, $bytes)
    Compare-PackageFiles
    Invoke-PackageProbe 0 '--remove'
    Invoke-PackageProbe 5 '--remove'
    if ($dir.GetFileSystemInfos().Count) { throw 'package leftover' }
    Write-Host "$Guest package rollback, two PE hashes, tamper refusal and removal passed"
} finally {
    $dir.Delete($true)
}
} finally {
    Exit-InchikiWorkspace $inchikiPriorTemp
}

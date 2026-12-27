# Runs only the matching native EXE on a disposable Windows worker.
# The setup PE is locked by record-reference.ps1. Pin both firewall paths
# before setup creates the application directory and starts the child.
param([string]$Guest, [string]$Program, [string]$Digest, [string[]]$Block)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/../workspace.ps1"
$inchikiPriorTemp = Enter-InchikiWorkspace
try {
. "$PSScriptRoot/../tray/documents.ps1"
$dir = [IO.Directory]::CreateTempSubdirectory('inchiki-tray-setup-')
$names = @{ x86_64 = '仕分け64'; aarch64 = '仕分けARM' }
$launch = if ($Guest -eq 'x86_64') { '--launch-x64' } else { '--launch-arm64' }
$child = Join-Path $dir.FullName $names[$Guest] "$Guest.exe"
$childRules = @()
function Invoke-TraySetup([int]$Result, [string]$Mode = '') {
    $p = [Diagnostics.Process]::new()
    try {
        $p.StartInfo.FileName = $Program
        $p.StartInfo.WorkingDirectory = $dir.FullName
        $p.StartInfo.UseShellExecute = $false
        if ($Mode) { $p.StartInfo.ArgumentList.Add($Mode) }
        Confirm-RecordBlock -Path $Program -RuleNames $Block
        Confirm-RecordBlock -Path $child -RuleNames $childRules.Name
        if (!$p.Start()) { throw "traysetup $Mode start" }
        if (!$p.WaitForExit(10000)) { $p.Kill($true); $p.WaitForExit(); throw "traysetup $Mode timeout" }
        if ($p.ExitCode -ne $Result) { throw "traysetup $Mode exit=$($p.ExitCode) expected=$Result" }
    } finally {
        $p.Dispose()
    }
}
function Test-TrayImages {
    $approved = Get-Content "$PSScriptRoot/../tray/SHA256SUMS"
    foreach ($cpu in 'aarch64','x86_64') {
        $folder = [IO.DirectoryInfo]::new((Join-Path $dir.FullName $names[$cpu]))
        if (!$folder.Exists -or $folder.GetFileSystemInfos().Count -ne 2) { throw "traysetup $cpu folder" }
        foreach ($base in "$cpu.exe",'IBCatalog.dll') {
            $file = Join-Path $folder.FullName $base
            $key = if ($base -eq 'IBCatalog.dll') { "$cpu/$base" } else { $base }
            $sha = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant()
            if ($approved -cnotcontains "$sha  $key") { throw "traysetup $key digest" }
            Write-Host "$Guest traysetup installed $key $sha"
        }
    }
}
try {
    foreach ($direction in 'Outbound','Inbound') {
        $childRules += New-NetFirewallRule -DisplayName "Inchiki tray child $direction" -Direction $direction -Program $child -Action Block -Profile Any
    }
    $conflict = $dir.CreateSubdirectory($names['aarch64'])
    Invoke-TraySetup 183
    if ($dir.GetFileSystemInfos().Count -ne 1 -or $conflict.GetFileSystemInfos().Count) { throw 'traysetup rollback' }
    $conflict.Delete()
    Invoke-TraySetup 9 '--unknown'
    Invoke-TraySetup 5 '--remove'
    Invoke-TraySetup 0 $launch
    Invoke-TraySetup 183
    Invoke-TraySetup 0 '--verify'
    Test-TrayImages
    Test-Catalog -Filed @() -Directories 4
    $dll = Join-Path $dir.FullName $names[$Guest] 'IBCatalog.dll'
    $bytes = [IO.File]::ReadAllBytes($dll)
    $bytes[-1] = $bytes[-1] -bxor 1
    [IO.File]::WriteAllBytes($dll, $bytes)
    Invoke-TraySetup 5 '--remove'
    $bytes[-1] = $bytes[-1] -bxor 1
    [IO.File]::WriteAllBytes($dll, $bytes)
    Test-TrayImages
    Invoke-TraySetup 0 '--remove'
    Test-Catalog -Filed @()
    Write-Host "$Guest traysetup $Digest rollback, launch, four files, DLL tamper refusal and eight surviving documents passed"
} finally {
    try { $dir.Delete($true) }
    finally { foreach ($r in $childRules) { Remove-NetFirewallRule -Name $r.Name } }
}
} finally {
    Exit-InchikiWorkspace $inchikiPriorTemp
}

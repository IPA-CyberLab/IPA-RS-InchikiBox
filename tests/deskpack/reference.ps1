# Run only the native installer in an empty, disposable directory. The
# copied payload is checked as data and is never executed by this script.
param([string]$Guest, [string]$Program, [string]$Digest, [string[]]$Block)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/../workspace.ps1"
$inchikiPriorTemp = Enter-InchikiWorkspace
try {
$dir = [IO.Directory]::CreateTempSubdirectory('inchiki-deskpack-')
function Invoke-Deskpack {
    param([int]$Expected, [string]$Mode = '')
    $p = [Diagnostics.Process]::new()
    try {
        $p.StartInfo.FileName = $Program
        $p.StartInfo.WorkingDirectory = $dir.FullName
        $p.StartInfo.UseShellExecute = $false
        if ($Mode) { $p.StartInfo.ArgumentList.Add($Mode) }
        Confirm-RecordBlock -Path $Program -RuleNames $Block
        if (!$p.Start()) { throw 'deskpack start' }
        if (!$p.WaitForExit(8000)) { $p.Kill($true); $p.WaitForExit(); throw 'deskpack timeout' }
        if ($p.ExitCode -ne $Expected) { throw "deskpack $Mode exit=$($p.ExitCode) expected=$Expected" }
    } finally {
        $p.Dispose()
    }
}
function Test-DeskpackFile {
    param([string]$Suite, [string]$Folder, [string]$Leaf, [string]$Key)
    $original = Get-Content -LiteralPath "$PSScriptRoot/../$Suite/SHA256SUMS"
    $item = Join-Path $dir.FullName $Folder $Leaf
    $hash = (Get-FileHash -LiteralPath $item -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($original -cnotcontains "$hash  $Key") { throw "deskpack $Suite/$Key digest" }
}
try {
    Invoke-Deskpack 9 '--unknown'
    Invoke-Deskpack 5 '--verify'
    Invoke-Deskpack 0
    Invoke-Deskpack 183
    if ($dir.GetFileSystemInfos().Count -ne 5) { throw 'deskpack folder count' }
    foreach ($folder in $dir.GetDirectories()) {
        if ($folder.GetFileSystemInfos().Count -ne 2) { throw 'deskpack file count' }
    }
    Invoke-Deskpack 0 '--verify'
    foreach ($arch in 'x86_64','aarch64') {
        Test-DeskpackFile 'kanban' '仕事の流れ' "$arch.exe" "$arch.exe"
        Test-DeskpackFile 'zgroup' '窓順' "$arch.exe" "$arch.exe"
        Test-DeskpackFile 'quartet' '四人組' "$arch.exe" "$arch.exe"
        $library = if ($arch -eq 'x86_64') { '部品64' } else { '部品ARM' }
        Test-DeskpackFile 'modules' $library 'client.exe' "$arch/client.exe"
        Test-DeskpackFile 'modules' $library 'ibhelper.dll' "$arch/ibhelper.dll"
    }
    Invoke-Deskpack 0 '--remove'
    if ($dir.GetFileSystemInfos().Count) { throw 'deskpack left files' }
    Write-Host "$Guest deskpack $Digest ten payload files, duplicate, verification and removal passed"
} finally {
    $dir.Delete($true)
}
} finally {
    Exit-InchikiWorkspace $inchikiPriorTemp
}

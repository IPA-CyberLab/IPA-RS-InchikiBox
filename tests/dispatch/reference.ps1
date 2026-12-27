# The caller pins this native PE and blocks both network directions.
param([string]$Guest, [string]$Program, [string]$Digest, [string[]]$Block)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/../workspace.ps1"
$inchikiPriorTemp = Enter-InchikiWorkspace
try {
$dir = [IO.Directory]::CreateTempSubdirectory('inchiki-dispatch-')
try {
    $file = Join-Path $dir.FullName '配送見本.txt'
    $expected = [Text.Encoding]::Unicode.GetBytes(([string][char]0xfeff) + '名古屋・速達便・中箱・午前中')
    foreach ($option in '--check','--reopen') {
        $p = [Diagnostics.Process]::new()
        try {
            $p.StartInfo.FileName = $Program
            $p.StartInfo.WorkingDirectory = $dir.FullName
            $p.StartInfo.UseShellExecute = $false
            $p.StartInfo.ArgumentList.Add($option)
            Confirm-RecordBlock -Path $Program -RuleNames $Block
            if (!$p.Start()) { throw "dispatch $option start" }
            if (!$p.WaitForExit(8000)) { $p.Kill($true); $p.WaitForExit(); throw "dispatch $option timeout" }
            if ($p.ExitCode) { throw "dispatch $option step $($p.ExitCode)" }
        } finally {
            $p.Dispose()
        }
        $bytes = [IO.File]::ReadAllBytes($file)
        if ($dir.GetFileSystemInfos().Count -ne 1 -or
            [Convert]::ToHexString($bytes) -cne [Convert]::ToHexString($expected)) {
            throw "dispatch $option slip mismatch"
        }
        Write-Host "$Guest dispatch $Digest $option exit=0 amount=980 bytes=$($bytes.Length)"
    }
} finally {
    $dir.Delete($true)
}
} finally {
    Exit-InchikiWorkspace $inchikiPriorTemp
}

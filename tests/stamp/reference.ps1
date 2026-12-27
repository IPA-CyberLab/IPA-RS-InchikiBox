# The caller pins this native PE and blocks both network directions.
param([string]$Guest, [string]$Program, [string]$Digest, [string[]]$Block)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/../workspace.ps1"
$inchikiPriorTemp = Enter-InchikiWorkspace
try {
$dir = [IO.Directory]::CreateTempSubdirectory('inchiki-stamp-')
try {
    $file = Join-Path $dir.FullName '絵見本.bmp'
    $expected = [byte[]]::new(630)
    $expected[0] = 66
    $expected[1] = 77
    $expected[2] = 118
    $expected[3] = 2
    $expected[10] = 54
    $expected[14] = 40
    $expected[18] = 16
    $expected[22] = 12
    $expected[26] = 1
    $expected[28] = 24
    $expected[34] = 64
    $expected[35] = 2
    $rgb = @(0xfffbef,0x233752,0x22655e,0x77cbb4,0xf5c65c,0xdc5f48,0xf6b49b,0x6e94bd)
    for ($y = 0; $y -lt 12; ++$y) {
        for ($x = 0; $x -lt 16; ++$x) {
            $i = 0
            if (!$y) {
                if (!$x) { $i = 3 } elseif ($x -eq 15) { $i = 2 }
            } elseif ($y -eq 11) {
                if (!$x) { $i = 4 } elseif ($x -eq 15) { $i = 5 }
            } elseif ($x -eq ($y + 1)) { $i = 7 }
            elseif ($x -eq ($y + 2)) { $i = 1 }
            $offset = 54 + 3 * (16 * (11 - $y) + $x)
            [Array]::Copy([BitConverter]::GetBytes([int]$rgb[$i]), 0, $expected, $offset, 3)
        }
    }
    foreach ($option in '--check','--reopen') {
        $p = [Diagnostics.Process]::new()
        try {
            $p.StartInfo.FileName = $Program
            $p.StartInfo.WorkingDirectory = $dir.FullName
            $p.StartInfo.UseShellExecute = $false
            $p.StartInfo.ArgumentList.Add($option)
            Confirm-RecordBlock -Path $Program -RuleNames $Block
            if (!$p.Start()) { throw "stamp $option start" }
            if (!$p.WaitForExit(8000)) { $p.Kill($true); $p.WaitForExit(); throw "stamp $option timeout" }
            if ($p.ExitCode) { throw "stamp $option step $($p.ExitCode)" }
        } finally {
            $p.Dispose()
        }
        $bytes = [IO.File]::ReadAllBytes($file)
        if ($dir.GetFileSystemInfos().Count -ne 1 -or
            [Convert]::ToHexString($bytes) -cne [Convert]::ToHexString($expected)) {
            throw "stamp $option BMP mismatch"
        }
        Write-Host "$Guest stamp $Digest $option exit=0 width=16 height=12 bytes=$($bytes.Length)"
    }
} finally {
    $dir.Delete($true)
}
} finally {
    Exit-InchikiWorkspace $inchikiPriorTemp
}

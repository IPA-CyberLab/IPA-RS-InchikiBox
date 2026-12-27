# Called from record-reference.ps1 with a locked, hash-checked fixture.
# Keep the working directory separate from the application and its DLL.
param([string]$Guest, [string]$Program, [string]$Digest, [string[]]$Block)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/../workspace.ps1"
$inchikiPriorTemp = Enter-InchikiWorkspace
try {
$dir = [IO.Directory]::CreateTempSubdirectory('inchiki-tray-')
. "$PSScriptRoot/documents.ps1"
try {
    $key = "$Guest/IBCatalog.dll"
    $source = (Resolve-Path "$PSScriptRoot/$key").Path
    $dll = Join-Path ([IO.Path]::GetDirectoryName($Program)) 'IBCatalog.dll'
    [IO.File]::Copy($source, $dll, $false)
    $locked = [IO.File]::Open($dll, 'Open', 'Read', 'Read')
    try {
        $hash = (Get-FileHash -InputStream $locked -Algorithm SHA256).Hash.ToLowerInvariant()
        if ((Get-Content "$PSScriptRoot/SHA256SUMS") -cnotcontains "$hash  $key") { throw $key }
        foreach ($option in '--prepare','--check','--return') {
            $p = [Diagnostics.Process]::new()
            try {
                $p.StartInfo.FileName = $Program
                $p.StartInfo.WorkingDirectory = $dir.FullName
                $p.StartInfo.UseShellExecute = $false
                $p.StartInfo.ArgumentList.Add($option)
                Confirm-RecordBlock -Path $Program -RuleNames $Block
                if (!$p.Start()) { throw "tray $option start" }
                if (!$p.WaitForExit(8000)) { $p.Kill($true); $p.WaitForExit(); throw "tray $option timeout" }
                if ($p.ExitCode) { throw "tray $option step $($p.ExitCode)" }
            } finally {
                $p.Dispose()
            }
            if ($option -eq '--check') { Test-Catalog -Filed @(3,7) }
            else { Test-Catalog -Filed @() }
            Write-Host "$Guest tray $Digest dll=$hash $option exit=0 documents=8"
        }
    } finally {
        $locked.Dispose()
    }
    [IO.File]::Delete($dll)
} finally {
    $dir.Delete($true)
}
} finally {
    Exit-InchikiWorkspace $inchikiPriorTemp
}

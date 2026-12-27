# Called from record-reference.ps1 with a locked, hash-checked fixture.
# Keep the working directory separate from the application and its DLL.
param([string]$Guest, [string]$Program, [string]$Digest, [string[]]$Block)
$ErrorActionPreference = 'Stop'
$dir = [IO.Directory]::CreateTempSubdirectory('inchiki-tray-')
function Test-Catalog([int[]]$Filed) {
    if ($dir.GetDirectories().Count -ne 2 -or $dir.GetFiles().Count) { throw 'tray root' }
    $names = '会場予約','納品確認','撮影依頼','交通費精算','備品発注','図面の確認','展示計画','校正依頼'
    $owners = '企画部','営業部','広報室','経理部','総務課','設計室','企画部','編集部'
    $texts = '多目的室　午前','試作品　十二点','庭園の写真','大阪出張　往復','封筒と便箋','展示台の寸法','春の企画展','図録の初稿'
    foreach ($sub in '受信','保管') {
        $count = if ($sub -eq '保管') { $Filed.Count } else { 8 - $Filed.Count }
        $folder = [IO.DirectoryInfo]::new((Join-Path $dir.FullName $sub))
        if (!$folder.Exists -or $folder.GetFileSystemInfos().Count -ne $count) { throw "tray $sub count" }
    }
    foreach ($i in 0..7) {
        $sub = if ($Filed -contains ($i+1)) { '保管' } else { '受信' }
        $leaf = '{0:D2}　{1}.txt' -f ($i+1),$names[$i]
        $name = Join-Path $dir.FullName $sub $leaf
        $body = [string][char]0xfeff + $owners[$i] + "`r`n" + $texts[$i]
        $expected = [Text.Encoding]::Unicode.GetBytes($body)
        $actual = [IO.File]::ReadAllBytes($name)
        if ([Convert]::ToHexString($expected) -cne [Convert]::ToHexString($actual)) {
            throw "tray $sub $leaf content"
        }
    }
}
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

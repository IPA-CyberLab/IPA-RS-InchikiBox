# Called only from reference.ps1 after the OS, architecture and firewall checks.
param([Parameter(Mandatory)][ValidateSet('x86_64','aarch64')][string]$Guest)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/../workspace.ps1"
$inchikiPriorTemp = Enter-InchikiWorkspace
try {
$rules = @()
$paths = @{}
$dir = [IO.Directory]::CreateTempSubdirectory('inchiki-notes-')
try {
    foreach ($program in 'folio','postdoc') {
        $file = "$Guest.exe"
        $folder = "tests/$program"
        $path = (Resolve-Path "$folder/$file").Path
        $hash = (Get-FileHash $path -Algorithm SHA256).Hash.ToLowerInvariant()
        if ((Get-Content "$folder/SHA256SUMS") -cnotcontains "$hash  $file") { throw $path }
        Write-Host "$Guest notebook $program $hash"
        $paths[$program] = $path
        foreach ($direction in 'Inbound','Outbound') {
            $rule = New-NetFirewallRule -DisplayName "Inchiki $direction $program $file" -Program $path -Direction $direction -Action Block -Profile Any
            $rules += $rule
            $active = Get-NetFirewallRule -PolicyStore ActiveStore -Name $rule.Name
            if ($active.Enabled -ne 'True' -or $active.Action -ne 'Block') { throw 'firewall' }
        }
    }
    $file = Join-Path $dir.FullName '文机' 'メモ01.txt'
    foreach ($round in 1,2) {
        $app = [Diagnostics.Process]::new()
        $control = [Diagnostics.Process]::new()
        $running = @()
        try {
            foreach ($p in $app,$control) {
                $p.StartInfo.WorkingDirectory = $dir.FullName
                $p.StartInfo.UseShellExecute = $false
            }
            $app.StartInfo.FileName = $paths['folio']
            if (!$app.Start()) { throw 'cannot start notebook' }
            $running += $app
            if (!$app.WaitForInputIdle(6000)) { throw "notebook readiness $($app.ExitCode)" }
            $text = if ($round -eq 1) { '東京の予定|後三時' } else { 'に出発日本。' }
            $control.StartInfo.FileName = $paths['postdoc']
            $control.StartInfo.Arguments = "$($app.Id) $round $text"
            if (!$control.Start()) { throw 'cannot start control' }
            $running += $control
            if (!$control.WaitForExit(6000) -or $control.ExitCode -ne 0) { throw "input step $($control.ExitCode)" }
            if (!$app.WaitForExit(6000) -or $app.ExitCode -ne 0) { throw "notebook exit $($app.ExitCode)" }
            $actual = [Convert]::ToHexString([IO.File]::ReadAllBytes($file))
            $content = "東京の予定`r`n後三時"
            if ($round -eq 2) { $content += 'に出発日本。' }
            $expected = 'FFFE' + [Convert]::ToHexString([Text.Encoding]::Unicode.GetBytes($content))
            Write-Host "$Guest notebook round=$round Ctrl=$($control.ExitCode) GUI=$($app.ExitCode) bytes=$actual"
            if ($actual -cne $expected) { throw 'notebook document mismatch' }
        } finally {
            foreach ($p in $running) {
                if (!$p.HasExited) { $p.Kill(); $p.WaitForExit() }
            }
            $control.Dispose()
            $app.Dispose()
        }
    }
} finally {
    foreach ($rule in $rules) { Remove-NetFirewallRule -Name $rule.Name }
    $dir.Delete($true)
}
} finally {
    Exit-InchikiWorkspace $inchikiPriorTemp
}

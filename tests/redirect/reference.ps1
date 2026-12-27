# Windows reference. Copy the original child and the matching parent into
# a private working directory. Block the actual launch paths in both directions.
param([Parameter(Mandatory)][ValidateSet('x86_64','aarch64')][string]$Guest,
      [ValidateSet('redirect','filechild')][string]$Suite='redirect')
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/../workspace.ps1"
$inchikiPriorTemp = Enter-InchikiWorkspace
try {
if (Get-NetFirewallProfile -PolicyStore ActiveStore | Where-Object Enabled -ne True) {
    throw 'Windows Firewall must be enabled'
}
$dir = [IO.Directory]::CreateTempSubdirectory('inchiki-redirect-')
$rules = @()
function Copy-Probe([string]$Folder, [string]$Name, [string]$Target) {
    Copy-Item -LiteralPath "$Folder/$Name" -Destination $Target -Force
    $hash = (Get-FileHash $Target -Algorithm SHA256).Hash.ToLowerInvariant()
    if ((Get-Content "$Folder/SHA256SUMS") -cnotcontains "$hash  $Name") { throw $Name }
    Write-Host "$Name $hash"
}
try {
    $parent = Join-Path $dir.FullName 'forward.exe'
    $child = Join-Path $dir.FullName 'sum.exe'
    Copy-Probe "$PSScriptRoot/../$Suite" "$Guest.exe" $parent
    foreach ($path in $parent,$child) {
        foreach ($direction in 'Outbound','Inbound') {
            $rule = New-NetFirewallRule -DisplayName "Inchiki redirect $direction" -Direction $direction -Program $path -Action Block -Profile Any
            $rules += $rule
            $active = Get-NetFirewallRule -PolicyStore ActiveStore -Name $rule.Name
            if ($active.Enabled -ne 'True' -or $active.Action -ne 'Block') { throw 'firewall' }
        }
    }
    foreach ($opt in '0','z') {
        Copy-Probe "$PSScriptRoot/../pe" "$Guest-O$opt.exe" $child
        foreach ($hex in Get-Content "$PSScriptRoot/../vectors.hex") {
            $bytes = [Convert]::FromHexString($hex)
            $sum = 0
            foreach ($b in $bytes) { $sum += [int]$b }
            $p = [Diagnostics.Process]::new()
            $data = [IO.MemoryStream]::new()
            try {
                $p.StartInfo.FileName = $parent
                $p.StartInfo.WorkingDirectory = $dir.FullName
                $p.StartInfo.UseShellExecute = $false
                $p.StartInfo.RedirectStandardInput = $true
                $p.StartInfo.RedirectStandardOutput = $true
                if (!$p.Start()) { throw 'start' }
                $pipe = $p.StandardInput.BaseStream
                $pipe.Write($bytes,0,$bytes.Length)
                $pipe.Close()
                if (!$p.WaitForExit(8000)) { $p.Kill($true); throw 'redirect timeout' }
                $p.StandardOutput.BaseStream.CopyTo($data)
                $stdout = [Text.Encoding]::ASCII.GetString($data.ToArray())
                if ($stdout -cne "$sum" -or $p.ExitCode -ne ($sum % 251)) {
                    throw "$Suite $hex -> $stdout $($p.ExitCode)"
                }
                Write-Host "$Suite $Guest-O$opt $hex out=$stdout rc=$($p.ExitCode)"
            } finally {
                $p.Dispose()
                $data.Dispose()
            }
        }
    }
} finally {
    foreach ($rule in $rules) { Remove-NetFirewallRule -Name $rule.Name }
    $dir.Delete($true)
}
} finally {
    Exit-InchikiWorkspace $inchikiPriorTemp
}

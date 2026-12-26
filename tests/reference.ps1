# Standalone Windows reference only. Use disposable, authorized CI machines.
$ErrorActionPreference = 'Stop'
$arch = [System.Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString()
$guest = switch ($arch) { 'X64' {'x86_64'} 'Arm64' {'aarch64'} default {throw $arch} }
$commit = git rev-parse HEAD
$os = Get-CimInstance Win32_OperatingSystem
$cpu = (Get-CimInstance Win32_Processor | Select-Object -First 1).Name
Write-Host "$($os.Caption) $($os.Version) $arch $cpu"
if (Get-NetFirewallProfile -PolicyStore ActiveStore | Where-Object Enabled -ne True) {
    throw 'Windows Firewall must be enabled'
}
foreach ($opt in '0','z','file') {
    $folder = "tests/pe"
    $name = "$guest-O$opt.exe"
    if ($opt -eq "file") { $folder = "tests/file"
        $name = "$guest.exe"
    }
    $path = (Resolve-Path "$folder/$name").Path
    $hash = (Get-FileHash $path -Algorithm SHA256).Hash.ToLowerInvariant()
    if ((Get-Content "$folder/SHA256SUMS") -cnotcontains "$hash  $name") { throw $name }
    $rules = @()
    try {
        foreach ($direction in 'Outbound','Inbound') {
            $rule = New-NetFirewallRule -DisplayName "Inchiki CI $direction $name" -Direction $direction -Program $path -Action Block -Profile Any
            $rules += $rule
            $active = Get-NetFirewallRule -PolicyStore ActiveStore -Name $rule.Name
            if ($active.Enabled -ne 'True' -or $active.Action -ne 'Block') { throw 'firewall' }
        }
        if ($opt -eq 'file') {
            $dir = [IO.Directory]::CreateTempSubdirectory('inchiki-')
            try {
                $p = Start-Process -FilePath $path -WorkingDirectory $dir.FullName -NoNewWindow -PassThru
                if (!$p.WaitForExit(5000)) { $p.Kill(); throw 'timeout' }
                if ($p.ExitCode -ne 0) { throw "file probe step $($p.ExitCode)" }
                $data = [IO.File]::ReadAllBytes((Join-Path $dir.FullName 'data.bin'))
                if ([Convert]::ToHexString($data) -ne '13120C15') { throw 'file data' }
                Write-Host "$commit $guest file-sharing $hash exit=0"
            } finally {
                $dir.Delete($true)
            }
            continue
        }
        foreach ($hex in Get-Content tests/vectors.hex) {
            $bytes = [Convert]::FromHexString($hex)
            $sum = 0
            foreach ($b in $bytes) { $sum += [int]$b }
            $p = [Diagnostics.Process]::new()
            $p.StartInfo.FileName = $path
            $p.StartInfo.UseShellExecute = $false
            $p.StartInfo.RedirectStandardInput = $true
            $p.StartInfo.RedirectStandardOutput = $true
            $timer = [Diagnostics.Stopwatch]::StartNew()
            if (!$p.Start()) { throw 'start' }
            $pipe = $p.StandardInput.BaseStream
            $pipe.Write($bytes,0,$bytes.Length)
            $pipe.Close()
            if (!$p.WaitForExit(5000)) { $p.Kill(); throw 'timeout' }
            $timer.Stop()
            $data = [IO.MemoryStream]::new()
            $p.StandardOutput.BaseStream.CopyTo($data)
            $stdout = [Text.Encoding]::ASCII.GetString($data.ToArray())
            if ($stdout -cne "$sum" -or $p.ExitCode -ne ($sum % 251)) { throw "$hex -> $stdout $($p.ExitCode)" }
            $ns = [long]($timer.Elapsed.TotalMilliseconds * 1000000)
            $peak = $null
            try { $peak = $p.PeakWorkingSet64 } catch {}
            Write-Host "$commit`t$guest`t$($os.Version)`treference`t$name`t$hash`t$hex`t$stdout`t$($p.ExitCode)`t$ns`t$peak"
            $p.Dispose()
        }
    } finally {
        foreach ($rule in $rules) { Remove-NetFirewallRule -Name $rule.Name }
    }
}

# Standalone Windows reference only. Use disposable, authorized CI machines.
param([switch]$SmokeOnly, [switch]$DisposableClipboard, [switch]$DisposableRegistry)
$ErrorActionPreference = 'Stop'
$arch = [System.Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString()
$guest = switch ($arch) { 'X64' {'x86_64'} 'Arm64' {'aarch64'} default {throw $arch} }
$commit = git rev-parse HEAD
$os = Get-CimInstance Win32_OperatingSystem
$version = Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion'
$fullBuild = "$($version.CurrentBuildNumber).$($version.UBR)"
$ui = (Get-UICulture).Name
$system = (Get-WinSystemLocale).Name
$locale = (Get-Culture).Name
$target = $os.ProductType -eq 1 -and $version.DisplayVersion -eq '26H2' -and
    $fullBuild -eq '26300.10253' -and $ui -eq 'ja-JP' -and $system -eq 'ja-JP' -and $locale -eq 'ja-JP'
Write-Host "Windows build=$fullBuild release=$($version.DisplayVersion) UI=$ui locale=$locale system=$system target=$target"
if (!$target -and !$SmokeOnly) { throw 'Requires Windows 11 26H2 26300.10253 ja-JP' }
$cpu = (Get-CimInstance Win32_Processor | Select-Object -First 1).Name
Write-Host "$($os.Caption) $($os.Version) $arch $cpu"
if (Get-NetFirewallProfile -PolicyStore ActiveStore | Where-Object Enabled -ne True) {
    throw 'Windows Firewall must be enabled'
}
$testOrder = '0','z','2','3','wd0','wd1','wd2','env0','env1','env2','file','volume','storage','pathsize','locations','folders','nls','rtljp','timezone','package','bigfile'
$testOrder += 'records','stock','countbits','pixelmix','flagstate','flagparts'
$testOrder += 'ntsync','ntmem','platform','osclassic','oscurrent','vercheck','vermasks','verorder','vercondition','verlayout','fileversion','versionbounds','versionbytes','versionedge','resources','keymap','placement','windowstate','focus','rtlstrings','rtlcodes','rtlnums','rtlutf','rtlbad','shrink','ntheap','globalmem','ntkeys','ntvalues','keybounds','valueindex','keypeaks','keylayout','keylengths','keylife','subkeys','keyorder','keypersist','keytimes','syncex','bulk','raster','paint','blit','tls','gui','alloc','text','transfer','parallel','threads','resolver','loaded','locks','unwind','pump','sync','channel','ntstatus','ownership','sections','lifetime','sharing','atomicpair','copydata','diskview','quartet','zgroup','calendar','launch','origin','real','rounds','walk','seh','resumed','filters','pipeinfo','once','guard','veh','ordered','faults','dll','regions','modules','chain','visits','dynamic'
foreach ($opt in $testOrder) {
    if ($opt -eq 'records') {
        ./tests/record-reference.ps1 -Guest $guest -Locale $locale -DisposableClipboard:$DisposableClipboard -DisposableRegistry:$DisposableRegistry
        continue
    }
    if ($opt -eq "rtljp" -and !$target) { Write-Host "$guest rtljp requires the Japanese reference"; continue }
    $regFixture = $opt -in 'ntkeys','ntvalues','keybounds','valueindex','keypeaks','keylayout','keylengths','keylife','subkeys','keyorder','keypersist','keytimes'
    if ($regFixture) {
        if (!$DisposableRegistry) { continue }
        $tempKey = 'HKCU:\Software\InchikiBox-NtKey-7E16'
        if (Test-Path -LiteralPath $tempKey) { throw "Registry probe requires an unused test key" }
    }
    $folder = "tests/pe"
    $name = "$guest-O$opt.exe"
    if ($opt -in 'countbits','pixelmix','flagstate','flagparts') {
        $folder = "tests/$opt"
        $name = "$guest.exe"
    }
    if ($opt -in "file","volume","storage","pathsize","locations","folders") { $folder = "tests/$opt"
        $name = "$guest.exe"
    }
    if ($opt -in 'nls','rtljp','timezone','package','bigfile','ntsync','ntmem','platform','osclassic','oscurrent','vercheck','vermasks','verorder','vercondition','verlayout','fileversion','versionbounds','versionbytes','versionedge','resources','keymap','placement','windowstate','focus','rtlstrings','rtlcodes','rtlnums','rtlutf','rtlbad','shrink','ntheap','globalmem','ntkeys','ntvalues','keybounds','valueindex','keypeaks','keylayout','keylengths','keylife','subkeys','keyorder','keypersist','keytimes','syncex','bulk','raster','paint','blit','tls','gui','alloc','text','transfer','parallel','threads','resolver','loaded','locks','unwind','pump','sync','channel','ntstatus','ownership','sections','lifetime','sharing','atomicpair','copydata','diskview','quartet','zgroup','calendar','origin','real','rounds','walk','seh','resumed','filters','pipeinfo','once','guard','veh','ordered','faults') {
        $folder = "tests/$opt"
        $name = "$guest.exe"
    }
    if ($opt -in 'env0','env1','env2') {
        $folder = 'tests/variables'
        $name = "$guest/$opt.exe"
    }
    if ($opt -in 'wd0','wd1','wd2') {
        $folder = 'tests/workdir'
        $name = "$guest/$opt.exe"
    }
    if ($opt -eq 'launch') {
        $folder = 'tests/launch'
        $name = "$guest/family.exe"
    }
    if ($opt -eq 'stock') {
        $folder = 'tests/stock'
        $name = "$guest/depot.exe"
        $lib = "$guest/IBStock.dll"
        $libhash = (Get-FileHash "$folder/$lib" -Algorithm SHA256).Hash.ToLowerInvariant()
        if ((Get-Content "$folder/SHA256SUMS") -cnotcontains "$libhash  $lib") { throw $lib }
    }
    if ($opt -eq "gui") { $name = "$guest-self.exe" }
    if ($opt -in 'osclassic','oscurrent') {
        $folder = 'tests/osversion'
        $name = "$guest-$($opt.Substring(2)).exe"
    }
    $manifest = 'SHA256SUMS'
    if ($opt -eq 'dynamic') {
        $folder = 'tests/dynamic'
        $name = "$guest/client.exe"
        foreach ($library in 'IBInk.dll','IBRefuse.dll','IBPage.dll') {
            $lib = "$guest/$library"
            $libhash = (Get-FileHash "$folder/$lib" -Algorithm SHA256).Hash.ToLowerInvariant()
            if ((Get-Content "$folder/SHA256SUMS") -cnotcontains "$libhash  $lib") { throw $lib }
            Write-Host "$guest dynamic $lib=$libhash"
        }
    }
    if ($opt -in 'dll','regions','modules','chain','visits') {
        $folder = if ($opt -eq 'modules') { 'tests/modules' } else { 'tests/dll' }
        $name = if ($opt -eq 'regions') { "$guest/regions.exe" } else { "$guest/client.exe" }
        if ($opt -eq 'regions') { $manifest = 'REGIONS.sha256' }
        if ($opt -in 'chain','visits') {
            $folder = 'tests/modules'
            $name = "$guest/$opt.exe"
            $manifest = if ($opt -eq 'chain') { 'CHAIN.sha256' } else { 'VISITS.sha256' }
            $relay = "$guest/relay.dll"
            $relayhash = (Get-FileHash "$folder/$relay" -Algorithm SHA256).Hash.ToLowerInvariant()
            if ((Get-Content "$folder/CHAIN.sha256") -cnotcontains "$relayhash  $relay") { throw $relay }
            Write-Host "$guest $opt relay=$relayhash"
        }
        $lib = if ($opt -in 'modules','chain','visits') { "$guest/ibhelper.dll" } else { "$guest/math.dll" }
        $libhash = (Get-FileHash "$folder/$lib" -Algorithm SHA256).Hash.ToLowerInvariant()
        if ((Get-Content "$folder/SHA256SUMS") -cnotcontains "$libhash  $lib") { throw $lib }
    }
    $path = (Resolve-Path "$folder/$name").Path
    $hash = (Get-FileHash $path -Algorithm SHA256).Hash.ToLowerInvariant()
    if ((Get-Content "$folder/$manifest") -cnotcontains "$hash  $name") { throw $name }
    $rules = @()
    try {
        foreach ($direction in 'Outbound','Inbound') {
            $rule = New-NetFirewallRule -DisplayName "Inchiki CI $direction $name" -Direction $direction -Program $path -Action Block -Profile Any
            $rules += $rule
            $active = Get-NetFirewallRule -PolicyStore ActiveStore -Name $rule.Name
            if ($active.Enabled -ne 'True' -or $active.Action -ne 'Block') { throw 'firewall' }
        }
        if ($opt -in 'keypersist','keytimes') {
            foreach ($visit in '1','2','3') {
                $p = Start-Process -FilePath $path -ArgumentList $visit -NoNewWindow -PassThru
                try {
                    if (!$p.WaitForExit(5000)) { $p.Kill(); throw "$opt timeout" }
                    if ($p.ExitCode -ne 0) { throw "$opt visit $visit step $($p.ExitCode)" }
                } finally {
                    $p.Dispose()
                }
            }
            if (Test-Path -LiteralPath $tempKey) { throw "$opt left test key" }
            Write-Host "$guest $opt $hash create/update/delete passed"
            continue
        }
        if ($opt -eq 'package') {
            & "$PSScriptRoot/package/reference.ps1" -Guest $guest -Executable $path
            Write-Host "$guest package $hash passed"
            continue
        }
        if ($opt -in 'flagstate','flagparts') {
            $parts = if ($opt -eq 'flagstate') { 1 } else { 8 }
            for ($part = 0; $part -lt $parts; $part++) {
                $p = [Diagnostics.Process]::new()
                $p.StartInfo.FileName = $path
                $p.StartInfo.UseShellExecute = $false
                if ($parts -gt 1) { $p.StartInfo.Arguments = "$part" }
                try {
                    if (!$p.Start()) { throw "$opt start" }
                    if (!$p.WaitForExit(6000)) { $p.Kill(); throw "$opt timeout" }
                    if ($p.ExitCode -ne 0) { throw "$opt part $part step $($p.ExitCode)" }
                } finally {
                    $p.Dispose()
                }
            }
            Write-Host "$guest $opt $hash two threads, 2048 results in $parts runs passed"
            continue
        }
        if ($opt -in 'bulk','countbits','pixelmix') {
            if ($opt -in 'countbits','pixelmix') {
                $vectors = Get-Content "$folder/vectors.txt"
                $bytes = [Convert]::FromHexString($vectors[0])
                $answer = [Convert]::FromHexString($vectors[1])
                if ($opt -eq 'pixelmix') {
                    if ($bytes.Length -ne 771 -or $answer.Length -ne 2313) { throw 'pixelmix vectors' }
                } elseif ($bytes.Length -ne 128 -or $answer.Length -ne 512) {
                    throw 'countbits vectors'
                }
            } else {
                $bytes = [byte[]]::new(8450)
                [Random]::Shared.NextBytes($bytes)
                $answer = $bytes
            }
            $p = [Diagnostics.Process]::new()
            $p.StartInfo.FileName = $path
            $p.StartInfo.UseShellExecute = $false
            $p.StartInfo.RedirectStandardInput = $true
            $p.StartInfo.RedirectStandardOutput = $true
            $memory = [IO.MemoryStream]::new()
            try {
                if (!$p.Start()) { throw "$opt start" }
                $read = $p.StandardOutput.BaseStream.CopyToAsync($memory)
                $inputPipe = $p.StandardInput.BaseStream
                $inputPipe.WriteByte($bytes[0])
                # Drain the single-byte buffer before using the bulk async
                # path on this non-seekable pipe.
                $inputPipe.Flush()
                $write = $inputPipe.WriteAsync($bytes, 1, $bytes.Length - 1)
                if (!$write.Wait(5000)) { throw "$opt input timeout" }
                $inputPipe.Flush()
                $inputPipe.Close()
                if (!$p.WaitForExit(5000) -or !$read.Wait(5000)) { throw "$opt output timeout" }
                $received = $memory.ToArray()
                if ($p.ExitCode -ne 0 -or $answer.Length -ne $received.Length) {
                    throw "$opt step $($p.ExitCode) expected=$($answer.Length) length=$($received.Length)"
                }
                for ($index = 0; $index -lt $answer.Length; $index++) {
                    if ($answer[$index] -ne $received[$index]) {
                        $lo = [Math]::Max(0,$index - 4)
                        $hi = [Math]::Min($answer.Length - 1,$index + 4)
                        throw "$opt mismatch at $index window=$lo..$hi expected=$($answer[$lo..$hi]) output=$($received[$lo..$hi])"
                    }
                }
                Write-Host "$guest $opt $hash output of $($answer.Length) bytes matched exit=$($p.ExitCode)"
            } finally {
                if ($p.Id -and !$p.HasExited) { $p.Kill() }
                $p.Dispose()
                $memory.Dispose()
            }
            continue
        }
        if ($opt -eq 'launch') {
            # The same file starts itself as a child. Both executions use
            # the same exact path covered by the two firewall rules.
            $p = Start-Process -FilePath $path -WorkingDirectory (Split-Path -Parent $path) -NoNewWindow -PassThru
            try {
                if (!$p.WaitForExit(8000)) { $p.Kill($true); throw 'child process timeout' }
                if ($p.ExitCode -ne 0) { throw "child process step $($p.ExitCode)" }
                Write-Host "$guest CreateProcessW $hash passed exit=0"
            } finally {
                $p.Dispose()
            }
            continue
        }
        if ($opt -in 'wd0','wd1','wd2') {
            $dir = [IO.Directory]::CreateTempSubdirectory('inchiki-wd-')
            try {
                $p = Start-Process -FilePath $path -WorkingDirectory $dir.FullName -NoNewWindow -PassThru
                try {
                    if (!$p.WaitForExit(8000)) { $p.Kill($true); throw 'child with directory timeout' }
                    if ($p.ExitCode -ne 0) { throw "$opt step $($p.ExitCode)" }
                    Write-Host "$guest $opt $hash current directory passed exit=0"
                } finally {
                    $p.Dispose()
                }
            } finally {
                $dir.Delete($true)
            }
            continue
        }
        if ($opt -in 'folders','pathsize','locations','bigfile') {
            $dir = [IO.Directory]::CreateTempSubdirectory('inchiki-folders-')
            try {
                $visits = if ($opt -in 'locations','bigfile') { 2 } else { 1 }
                foreach ($visit in 1..$visits) {
                    $p = [Diagnostics.Process]::new()
                    $p.StartInfo.FileName = $path
                    $p.StartInfo.WorkingDirectory = $dir.FullName
                    $p.StartInfo.UseShellExecute = $false
                    $p.StartInfo.RedirectStandardOutput = $true
                    $memory = [IO.MemoryStream]::new()
                    try {
                        if (!$p.Start()) { throw 'folders start' }
                        if (!$p.WaitForExit(5000)) { $p.Kill(); throw 'folders timeout' }
                        $p.StandardOutput.BaseStream.CopyTo($memory)
                        if ($opt -eq 'bigfile') {
                            $value = [Text.Encoding]::ASCII.GetString($memory.ToArray())
                            if ($p.ExitCode -ne 0 -or $value -cne "$visit") { throw "bigfile visit=$visit step=$($p.ExitCode)" }
                            if ($visit -eq 1) {
                                $stored = $dir.GetFiles('*.bin')
                                if ($stored.Count -ne 2 -or $stored[0].Length -ne 16513 -or $stored[1].Length -ne 16513) {
                                    throw 'bigfile saved length'
                                }
                            } elseif ($dir.GetFileSystemInfos().Count) { throw 'bigfile fixture remaining' }
                            Write-Host "$guest bigfile $hash visit=$visit length=16513 exit=0"
                            continue
                        }
                        if ($opt -eq 'folders') {
                            if ($p.ExitCode -ne 2 -or $memory.Length) { throw "initial full-path equality check changed" }
                            Write-Host "$guest $opt $hash strict-length exit=2"
                            continue
                        }
                        if ($p.ExitCode -ne 0 -or $memory.Length -ne 64) { throw "$opt visit=$visit step=$($p.ExitCode)" }
                        $raw = $memory.ToArray()
                        $report = (0..15 | ForEach-Object { [BitConverter]::ToUInt32($raw,4*$_) }) -join " "
                        Write-Host "$guest $opt $hash visit=$visit record=[$report]"
                        $expected = if ($opt -eq "pathsize") { "23 15 7 1 1 23 23 23 15 16 1 0 4 1 12 9" }
                            elseif ($visit -eq 1) { "1 23 7 3 183 2 32 4 7 16 3 18 2 145 16 0" }
                            else { "2 23 7 0 0 0 32 4 7 16 3 18 2 145 16 3" }
                        if ($report -ne $expected) { throw "$opt visit=$visit directory or path length mismatch" }
                    } finally {
                        $p.Dispose()
                        $memory.Dispose()
                    }
                }
            } finally {
                $dir.Delete($true)
            }
            continue
        }
        if ($opt -in 'ownership','sharing','atomicpair','copydata','diskview','quartet','zgroup') {
            $dir = [IO.Directory]::CreateTempSubdirectory('inchiki-')
            $members = if ($opt -in 'quartet','zgroup') { 4 } else { 2 }
            $visits = if ($opt -eq 'diskview') { 2 } else { 1 }
            try {
                foreach ($visit in 1..$visits) {
                    $pair = @()
                    try {
                        $elapsed = [Diagnostics.Stopwatch]::StartNew()
                        $started = @()
                        foreach ($slot in 1..$members) {
                            $p = [Diagnostics.Process]::new()
                            $p.StartInfo.FileName = $path
                            $p.StartInfo.WorkingDirectory = $dir.FullName
                            if ($opt -eq 'quartet') { $p.StartInfo.ArgumentList.Add("${slot}春0") }
                            if ($opt -eq 'zgroup') { $p.StartInfo.ArgumentList.Add([string]$slot) }
                            $p.StartInfo.UseShellExecute = $false
                            $p.StartInfo.RedirectStandardOutput = $true
                            if (!$p.Start()) { throw "$opt start $slot" }
                            $pair += $p
                            $started += $elapsed.ElapsedMilliseconds
                        }
                        $trace = ''
                        $codes = @()
                        foreach ($p in $pair) {
                            if (!$p.WaitForExit(7000)) {
                                $codes += 'timeout'
                                continue
                            }
                            $codes += $p.ExitCode
                            $trace += $p.StandardOutput.ReadToEnd()
                        }
                        if ($codes.Count -ne $members -or @($codes | Where-Object { $_ -ne 0 }).Count) {
                            throw "$opt visit=$visit start_ms=$($started -join ',') exits=$($codes -join ',') roles=[$trace]"
                        }
                        if ($opt -eq "copydata" -and $trace) { throw "unexpected window output" }
                        if ($opt -eq 'quartet') {
                            if ($trace -cne 'ABCD') { throw "$opt roles $trace" }
                        } elseif ($opt -eq 'zgroup') {
                            if ($trace -cnotmatch '^[ABCD?-]{42} -eq 1 -and $trace -cnotin 'AB','BA') { throw "$opt roles $trace" }
                        if ($visit -eq 2 -and $trace -cnotin 'CD','DC') { throw "$opt roles $trace" }
                        if ($opt -eq 'diskview') {
                            $bytes = [IO.File]::ReadAllBytes((Join-Path $dir.FullName '共同作業.bin'))
                            if ($bytes.Length -ne 4096 -or [BitConverter]::ToUInt32($bytes,0) -ne $visit -or
                                [Text.Encoding]::Unicode.GetString($bytes,4,4) -cne '共合' -or
                            [Text.Encoding]::Unicode.GetString($bytes,8,4) -cne '作業' -or
                                [BitConverter]::ToUInt32($bytes,4092) -ne (0x50c0de00 + $visit)) {
                                throw "file mapping round $visit"
                            }
                        }
                        Write-Host "$guest $opt $hash visit=$visit roles=$trace exit=0"
                    } finally {
                        foreach ($p in $pair) {
                            if (!$p.HasExited) { $p.Kill(); $p.WaitForExit() }
                            $p.Dispose()
                        }
                    }
                }
            } finally {
                $dir.Delete($true)
            }
            continue
        }
        if ($opt -eq 'calendar') {
            $p = [Diagnostics.Process]::new()
            $p.StartInfo.FileName = $path
            $p.StartInfo.UseShellExecute = $false
            $p.StartInfo.RedirectStandardOutput = $true
            $p.StartInfo.StandardOutputEncoding = [Text.UTF8Encoding]::new($false,$true)
            try {
                if (!$p.Start()) { throw 'calendar start' }
                $body = $p.StandardOutput.ReadToEndAsync()
                if (!$p.WaitForExit(6000)) { $p.Kill(); throw 'calendar timeout' }
                if ($p.ExitCode -ne 0) { throw "calendar step $($p.ExitCode)" }
                $trace = $body.GetAwaiter().GetResult()
                $data = [Text.Encoding]::UTF8.GetBytes($trace)
                Write-Host "$guest calendar $hash records=$([Convert]::ToBase64String($data))"
                $expected = [IO.File]::ReadAllLines("$folder/records.tsv") | ForEach-Object { $_.Split("`t")[0] }
                if ($expected.Length -ne 45 -or ![String]::Equals($trace, ($expected -join "`n") + "`n",
                        [StringComparison]::Ordinal)) { throw 'Japanese calendar data' }
            } finally {
                $p.Dispose()
            }
            continue
        }
        if ($opt -in 'env0','env1','env2','ntsync','ntmem','platform','osclassic','oscurrent','vercheck','vermasks','verorder','vercondition','verlayout','fileversion','versionbounds','versionbytes','versionedge','resources','keymap','placement','windowstate','focus','rtlstrings','rtlcodes','rtlnums','rtlutf','rtlbad','shrink','ntheap','globalmem','ntkeys','ntvalues','keybounds','valueindex','keypeaks','keylayout','keylengths','keylife','subkeys','keyorder','syncex','raster','origin','real','rounds','walk','seh','resumed','filters','pipeinfo','once','guard','regions') {
            $p = [Diagnostics.Process]::new()
            $p.StartInfo.FileName = $path
            $p.StartInfo.UseShellExecute = $false
            $p.StartInfo.RedirectStandardOutput = $true
            $memory = [IO.MemoryStream]::new()
            try {
                if (!$p.Start()) { throw 'observation' }
                # Expected unhandled exception termination can outlast a normal probe.
                $limit = if ($opt -eq "filters") { 20000 } else { 5000 }
                if (!$p.WaitForExit($limit)) { $p.Kill(); throw "$guest $opt $hash timeout after $limit ms" }
                $p.StandardOutput.BaseStream.CopyTo($memory)
                if ($opt -eq "shrink") {
                    $code = [Text.Encoding]::ASCII.GetString($memory.ToArray())
                    if ($p.ExitCode -ne 0 -or $memory.Length -ne 4 -or $code -cnotmatch "^[01]{4}$") { throw "shrink step $($p.ExitCode)" }
                    Write-Host "$guest shrink $hash in-place=$code"
                    continue
                }
                if ($opt -in 'ntsync','ntmem','platform','osclassic','oscurrent','vercheck','vermasks','verorder','vercondition','verlayout','fileversion','versionbounds','versionbytes','versionedge','resources','keymap','placement','windowstate','focus','rtlstrings','rtlcodes','rtlnums','rtlutf','rtlbad','ntheap','globalmem','ntkeys','ntvalues','keybounds','valueindex','keypeaks','keylayout','keylengths','keylife','subkeys','keyorder','syncex') {
                    if ($p.ExitCode -ne 0 -or $memory.Length -ne 384) { throw "$opt step $($p.ExitCode)" }
                    $raw = $memory.ToArray()
                    $report = (0..95 | ForEach-Object { [BitConverter]::ToUInt32($raw,4*$_) }) -join " "
                    Write-Host "$guest $opt $hash record=[$report]"
                    if ($regFixture) {
                        if (Test-Path -LiteralPath $tempKey) { throw "$opt left test key" }
                    }
                    if ($opt -eq "focus") {
                        # The GUI thread can get a non-active title even though
                        # its own popup is active. Match an entire trace.
                        $cases = (Get-Content "$folder/observed.txt"),(Get-Content "$folder/inactive.txt")
                        if ($report -cnotin $cases) { throw "focus trace mismatch" }
                        continue
                    }
                    if ($opt -in 'osclassic','oscurrent') {
                        $file = "$folder/$($opt.Substring(2)).txt"
                        $fields = (Get-Content $file).Split(' ')
                        $fields[3] = $os.BuildNumber
                        $fields[5] = $os.SuiteMask
                        # On the client reference, CIM reports 0x110 while
                        # user-mode RtlGetVersion reports 0x100. Server keeps
                        # the terminal services bit. Check all other bits.
                        if ($os.ProductType -eq 1) { $fields[5] = $os.SuiteMask -band 0xffef }
                        $fields[6] = $os.ProductType
                        if ($opt -eq 'oscurrent') { $fields[17] = $os.BuildNumber }
                        if ($report -cne ($fields -join ' ')) {
                            throw "$opt result mismatch, expected $($fields -join ' ')"
                        }
                        continue
                    }
                    $expectedReport = if ($opt -eq 'platform') { "$folder/$guest.txt" } else { "$folder/observed.txt" }
                    if ($opt -eq "keylife") { $expectedReport = "$folder/expected.txt" }
                    if ($report -cne (Get-Content $expectedReport)) { throw "$opt result mismatch" }
                    continue
                }
                if ($opt -eq 'raster') {
                    if ($p.ExitCode -ne 0 -or $memory.Length -ne 256) { throw "raster step $($p.ExitCode)" }
                    $raw = $memory.ToArray()
                    $report = (0..63 | ForEach-Object { [BitConverter]::ToUInt32($raw,4*$_) }) -join " "
                    Write-Host "$guest raster $hash record=[$report]"
                    if ($report -cne (Get-Content "$folder/observed.txt")) { throw "memory bitmap mismatch" }
                    continue
                }
                if ($opt -eq "filters") {
                    if ($p.ExitCode -ne -517733887 -or $memory.Length) { throw "no-unwind filter mismatch" }
                    Write-Host "$guest filters $hash no-unwind exit=0xe1240201"
                    continue
                }
                if ($p.ExitCode -ne 0 -or $memory.Length -ne 64) { throw "$opt step $($p.ExitCode)" }
                $raw = $memory.ToArray()
                if ($opt -in "env0","env1","env2","real","rounds","walk","seh","resumed") {
                    $report = (0..15 | ForEach-Object { [BitConverter]::ToUInt32($raw,4*$_) }) -join " "
                    Write-Host "$guest $opt $hash record=[$report]"
                    if ($opt -in "env0","env1","env2") {
                        if ($report -ne "0 203 1 123 0 87 4 123 4 123 3 123 0 123 33 33") {
                            throw "child environment, sizing or last-error mismatch"
                        }
                        continue
                    }
                    if ($opt -eq "real") {
                        if ($report -ne "2100799221 3242607303 0 3226019840 296204641 1070234518 1095237632 1063023047 3414163456 1083878059 2 1128267776 4294967291 11 2 2") {
                            throw "floating-point calculation or calling convention changed"
                        }
                        continue
                    }
                    if ($opt -in "walk","rounds") {
                        if ((Get-Content "$folder/records.tsv") -cnotcontains "$guest`t$report") {
                            throw "$opt record changed"
                        }
                        continue
                    }
                    if ($opt -eq "seh") {
                        if ($report -ne "0 1329 3762622771 1346 3762622772 1345 0 1329 3762622774 1346 3762622775 1345 3221225477 7 1 1") {
                            throw 'C exception dispatch changed'
                        }
                        continue
                    }
                    if ($report -ne "32771 1 32769 87 0 32771 1 32769 1 1 128 123 1723 12 172 73") {
                        throw 'exception continuation changed'
                    }
                    continue
                }
                if ($opt -eq "regions") {
                    $report = (0..15 | ForEach-Object { [BitConverter]::ToUInt32($raw,4*$_) }) -join " "
                    Write-Host "$guest regions $hash dll=$libhash record=[$report]"
                    if ($report -ne "128 2 128 32 128 2 128 4 128 2 128 32 4 4 4 4") { throw "region attributes" }
                    continue
                }
                if ($opt -eq "once") {
                    $report = (0..15 | ForEach-Object { [BitConverter]::ToUInt32($raw,4*$_) }) -join " "
                    Write-Host "$guest once $hash record=[$report]"
                    if ($report -ne "0 87 0 1460 15 0 31 19 0 31 0 4312 2 16931 0 3") { throw "initialization mismatch" }
                    continue
                }
                if ($opt -eq "guard") {
                    $report = (0..15 | ForEach-Object { [BitConverter]::ToUInt32($raw,4*$_) }) -join " "
                    Write-Host "$guest guard $hash record=[$report]"
                    if ($report -ne '0 2 0 1 4 0 2 1 1 4 0 2 0 1 4 260') { throw "guard record mismatch" }
                    continue
                }
                if ($opt -eq "pipeinfo") {
                    $report = (0..15 | ForEach-Object { [BitConverter]::ToUInt32($raw,4*$_) }) -join " "
                    Write-Host "$guest pipeinfo $hash record=[$report]"
                    if ($report -cne "13 64 64 1 13 64 64 1 12 64 64 1 535 231 121 233") { throw "pipe info changed" }
                    continue
                }
                $report = (0..7 | ForEach-Object { [BitConverter]::ToUInt64($raw,8*$_).ToString("x") }) -join ' '
                Write-Host "$guest origin $hash record=[$report]"
                if ($report -cne "e1230042 80 1 3 12345678abcdef 54321 0 1") { throw "exception record" }
            } finally {
                $memory.Dispose()
                $p.Dispose()
            }
            continue
        }
        if ($opt -in 'dll','modules','chain','visits','dynamic','stock') {
            $p = [Diagnostics.Process]::new()
            $p.StartInfo.FileName = $path
            $p.StartInfo.WorkingDirectory = Split-Path -Parent $path
            $p.StartInfo.UseShellExecute = $false
            $p.StartInfo.RedirectStandardOutput = $true
            try {
                if (!$p.Start()) { throw 'DLL probe start' }
                if (!$p.WaitForExit(6000)) { $p.Kill(); throw 'DLL probe timeout' }
                $trace = $p.StandardOutput.ReadToEnd()
                Write-Host "$guest $opt exe=$hash lib=$libhash callbacks=[$trace] exit=$($p.ExitCode)"
                if ($opt -eq 'dll') {
                    if ($p.ExitCode -ne 98 -or $trace) { throw 'math.dll' }
                } elseif ($opt -eq 'stock') {
                    if ($p.ExitCode -ne 0 -or $trace) { throw "stock DLL step $($p.ExitCode)" }
                } elseif ($opt -eq 'dynamic') {
                    if ($p.ExitCode -ne 0 -or $trace -cne 'cWaAbBjJiIkTeEdDlXgGfFYaAnNmMfFZaAbBgGfFRaASf!Fh') { throw "dynamic DLL step $($p.ExitCode)" }
                } elseif ($opt -eq 'chain') {
                    # Both Windows probes notify relay before ibhelper on
                    # thread start. The original assumption fails at 31.
                    if ($p.ExitCode -ne 31 -or $trace -cne 'aAbBcMjJiIkgGfFh') { throw 'DLL chain observation' }
                } elseif ($opt -eq 'visits') {
                    if ($p.ExitCode -ne 0 -or $trace -cne 'aAbBcVjJiIk1eEdDlXjJiIk1eEdDlYgGfFh') { throw "DLL visits step $($p.ExitCode)" }
                } elseif ($p.ExitCode -ne 0 -or $trace -cne 'aAbMiIjTdDeXfFg') { throw 'loader ordering' }
            } finally {
                $p.Dispose()
            }
            continue
        }
        if ($opt -in 'nls','rtljp','timezone','paint','blit','tls','gui','alloc','text','transfer','parallel','threads','resolver','loaded','locks','unwind','pump','sync','channel','ntstatus','sections','lifetime','veh','ordered','faults') {
            $p = Start-Process -FilePath $path -NoNewWindow -PassThru
            if (!$p.WaitForExit(5000)) { $p.Kill(); throw 'probe timeout' }
            $expected = if ($opt -eq "veh") { 2 } elseif ($opt -eq "sections") { 5 } else { 0 }
            if ($p.ExitCode -ne $expected) { throw "$opt step $($p.ExitCode)" }
            Write-Host "$guest $opt $hash passed exit=$($p.ExitCode)"
            continue
        }
        if ($opt -in 'volume','storage') {
            $dir = [IO.Directory]::CreateTempSubdirectory('inchiki-')
            $visits = if ($opt -eq 'volume') { 4 } else { 2 }
            try {
                foreach ($visit in 1..$visits) {
                    $p = [Diagnostics.Process]::new()
                    $p.StartInfo.FileName = $path
                    $p.StartInfo.WorkingDirectory = $dir.FullName
                    $p.StartInfo.UseShellExecute = $false
                    $p.StartInfo.RedirectStandardOutput = $true
                    try {
                        if (!$p.Start()) { throw 'volume start' }
                        if (!$p.WaitForExit(5000)) { $p.Kill(); throw 'volume timeout' }
                        if ($p.ExitCode -ne 0) { throw "$opt step $($p.ExitCode)" }
                        $pipe = $p.StandardOutput.BaseStream
                        if ($pipe.ReadByte() -ne $visit -or $pipe.ReadByte() -ne -1) { throw 'volume stdout' }
                        if ($opt -eq 'storage') {
                            $bytes = [IO.File]::ReadAllBytes((Join-Path $dir.FullName '保存.bin'))
                            if ([Convert]::ToHexString($bytes) -ne '41420000515A' -or $dir.GetFiles().Length -ne 1) {
                                throw 'replacement data'
                            }
                        } else {
                            $bytes = [IO.File]::ReadAllBytes((Join-Path $dir.FullName '訪問.bin'))
                            if ($bytes.Length -ne 1 -or $bytes[0] -ne $visit) { throw 'volume file' }
                        }
                    } finally {
                        $p.Dispose()
                    }
                }
                Write-Host "$commit $guest $opt $hash visits=$visits exit=0"
            } finally {
                $dir.Delete($true)
            }
            continue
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
./tests/postdoc/reference.ps1 -Guest $guest
./tests/redirect/reference.ps1 -Guest $guest
./tests/redirect/reference.ps1 -Guest $guest -Suite filechild
./tests/session/reference.ps1 -Guest $guest
./tests/session/reference.ps1 -Guest $guest -Suite pipes
./tests/session/reference.ps1 -Guest $guest -Suite duplex
if ($DisposableClipboard) {
    ./tests/session/reference.ps1 -Guest $guest -Suite clip
}
if ($DisposableRegistry) {
    ./tests/installer/reference.ps1 -Guest $guest
    ./tests/session/reference.ps1 -Guest $guest -Suite registry
    ./tests/session/reference.ps1 -Guest $guest -Suite regstate
}
) { throw "$opt order $trace" }
                        } elseif ($opt -ne "copydata" -and $visit -eq 1 -and $trace -cnotin 'AB','BA') { throw "$opt roles $trace" }
                        if ($visit -eq 2 -and $trace -cnotin 'CD','DC') { throw "$opt roles $trace" }
                        if ($opt -eq 'diskview') {
                            $bytes = [IO.File]::ReadAllBytes((Join-Path $dir.FullName '共同作業.bin'))
                            if ($bytes.Length -ne 4096 -or [BitConverter]::ToUInt32($bytes,0) -ne $visit -or
                                [Text.Encoding]::Unicode.GetString($bytes,4,4) -cne '共合' -or
                            [Text.Encoding]::Unicode.GetString($bytes,8,4) -cne '作業' -or
                                [BitConverter]::ToUInt32($bytes,4092) -ne (0x50c0de00 + $visit)) {
                                throw "file mapping round $visit"
                            }
                        }
                        Write-Host "$guest $opt $hash visit=$visit roles=$trace exit=0"
                    } finally {
                        foreach ($p in $pair) {
                            if (!$p.HasExited) { $p.Kill(); $p.WaitForExit() }
                            $p.Dispose()
                        }
                    }
                }
            } finally {
                $dir.Delete($true)
            }
            continue
        }
        if ($opt -eq 'calendar') {
            $p = [Diagnostics.Process]::new()
            $p.StartInfo.FileName = $path
            $p.StartInfo.UseShellExecute = $false
            $p.StartInfo.RedirectStandardOutput = $true
            $p.StartInfo.StandardOutputEncoding = [Text.UTF8Encoding]::new($false,$true)
            try {
                if (!$p.Start()) { throw 'calendar start' }
                $body = $p.StandardOutput.ReadToEndAsync()
                if (!$p.WaitForExit(6000)) { $p.Kill(); throw 'calendar timeout' }
                if ($p.ExitCode -ne 0) { throw "calendar step $($p.ExitCode)" }
                $trace = $body.GetAwaiter().GetResult()
                $data = [Text.Encoding]::UTF8.GetBytes($trace)
                Write-Host "$guest calendar $hash records=$([Convert]::ToBase64String($data))"
                $expected = [IO.File]::ReadAllLines("$folder/records.tsv") | ForEach-Object { $_.Split("`t")[0] }
                if ($expected.Length -ne 45 -or ![String]::Equals($trace, ($expected -join "`n") + "`n",
                        [StringComparison]::Ordinal)) { throw 'Japanese calendar data' }
            } finally {
                $p.Dispose()
            }
            continue
        }
        if ($opt -in 'env0','env1','env2','ntsync','ntmem','platform','osclassic','oscurrent','vercheck','vermasks','verorder','vercondition','verlayout','fileversion','versionbounds','versionbytes','versionedge','resources','keymap','placement','windowstate','focus','rtlstrings','rtlcodes','rtlnums','rtlutf','rtlbad','shrink','ntheap','globalmem','ntkeys','ntvalues','keybounds','valueindex','keypeaks','keylayout','keylengths','keylife','subkeys','keyorder','syncex','raster','origin','real','rounds','walk','seh','resumed','filters','pipeinfo','once','guard','regions') {
            $p = [Diagnostics.Process]::new()
            $p.StartInfo.FileName = $path
            $p.StartInfo.UseShellExecute = $false
            $p.StartInfo.RedirectStandardOutput = $true
            $memory = [IO.MemoryStream]::new()
            try {
                if (!$p.Start()) { throw 'observation' }
                # Expected unhandled exception termination can outlast a normal probe.
                $limit = if ($opt -eq "filters") { 20000 } else { 5000 }
                if (!$p.WaitForExit($limit)) { $p.Kill(); throw "$guest $opt $hash timeout after $limit ms" }
                $p.StandardOutput.BaseStream.CopyTo($memory)
                if ($opt -eq "shrink") {
                    $code = [Text.Encoding]::ASCII.GetString($memory.ToArray())
                    if ($p.ExitCode -ne 0 -or $memory.Length -ne 4 -or $code -cnotmatch "^[01]{4}$") { throw "shrink step $($p.ExitCode)" }
                    Write-Host "$guest shrink $hash in-place=$code"
                    continue
                }
                if ($opt -in 'ntsync','ntmem','platform','osclassic','oscurrent','vercheck','vermasks','verorder','vercondition','verlayout','fileversion','versionbounds','versionbytes','versionedge','resources','keymap','placement','windowstate','focus','rtlstrings','rtlcodes','rtlnums','rtlutf','rtlbad','ntheap','globalmem','ntkeys','ntvalues','keybounds','valueindex','keypeaks','keylayout','keylengths','keylife','subkeys','keyorder','syncex') {
                    if ($p.ExitCode -ne 0 -or $memory.Length -ne 384) { throw "$opt step $($p.ExitCode)" }
                    $raw = $memory.ToArray()
                    $report = (0..95 | ForEach-Object { [BitConverter]::ToUInt32($raw,4*$_) }) -join " "
                    Write-Host "$guest $opt $hash record=[$report]"
                    if ($regFixture) {
                        if (Test-Path -LiteralPath $tempKey) { throw "$opt left test key" }
                    }
                    if ($opt -eq "focus") {
                        # The GUI thread can get a non-active title even though
                        # its own popup is active. Match an entire trace.
                        $cases = (Get-Content "$folder/observed.txt"),(Get-Content "$folder/inactive.txt")
                        if ($report -cnotin $cases) { throw "focus trace mismatch" }
                        continue
                    }
                    if ($opt -in 'osclassic','oscurrent') {
                        $file = "$folder/$($opt.Substring(2)).txt"
                        $fields = (Get-Content $file).Split(' ')
                        $fields[3] = $os.BuildNumber
                        $fields[5] = $os.SuiteMask
                        # On the client reference, CIM reports 0x110 while
                        # user-mode RtlGetVersion reports 0x100. Server keeps
                        # the terminal services bit. Check all other bits.
                        if ($os.ProductType -eq 1) { $fields[5] = $os.SuiteMask -band 0xffef }
                        $fields[6] = $os.ProductType
                        if ($opt -eq 'oscurrent') { $fields[17] = $os.BuildNumber }
                        if ($report -cne ($fields -join ' ')) {
                            throw "$opt result mismatch, expected $($fields -join ' ')"
                        }
                        continue
                    }
                    $expectedReport = if ($opt -eq 'platform') { "$folder/$guest.txt" } else { "$folder/observed.txt" }
                    if ($opt -eq "keylife") { $expectedReport = "$folder/expected.txt" }
                    if ($report -cne (Get-Content $expectedReport)) { throw "$opt result mismatch" }
                    continue
                }
                if ($opt -eq 'raster') {
                    if ($p.ExitCode -ne 0 -or $memory.Length -ne 256) { throw "raster step $($p.ExitCode)" }
                    $raw = $memory.ToArray()
                    $report = (0..63 | ForEach-Object { [BitConverter]::ToUInt32($raw,4*$_) }) -join " "
                    Write-Host "$guest raster $hash record=[$report]"
                    if ($report -cne (Get-Content "$folder/observed.txt")) { throw "memory bitmap mismatch" }
                    continue
                }
                if ($opt -eq "filters") {
                    if ($p.ExitCode -ne -517733887 -or $memory.Length) { throw "no-unwind filter mismatch" }
                    Write-Host "$guest filters $hash no-unwind exit=0xe1240201"
                    continue
                }
                if ($p.ExitCode -ne 0 -or $memory.Length -ne 64) { throw "$opt step $($p.ExitCode)" }
                $raw = $memory.ToArray()
                if ($opt -in "env0","env1","env2","real","rounds","walk","seh","resumed") {
                    $report = (0..15 | ForEach-Object { [BitConverter]::ToUInt32($raw,4*$_) }) -join " "
                    Write-Host "$guest $opt $hash record=[$report]"
                    if ($opt -in "env0","env1","env2") {
                        if ($report -ne "0 203 1 123 0 87 4 123 4 123 3 123 0 123 33 33") {
                            throw "child environment, sizing or last-error mismatch"
                        }
                        continue
                    }
                    if ($opt -eq "real") {
                        if ($report -ne "2100799221 3242607303 0 3226019840 296204641 1070234518 1095237632 1063023047 3414163456 1083878059 2 1128267776 4294967291 11 2 2") {
                            throw "floating-point calculation or calling convention changed"
                        }
                        continue
                    }
                    if ($opt -in "walk","rounds") {
                        if ((Get-Content "$folder/records.tsv") -cnotcontains "$guest`t$report") {
                            throw "$opt record changed"
                        }
                        continue
                    }
                    if ($opt -eq "seh") {
                        if ($report -ne "0 1329 3762622771 1346 3762622772 1345 0 1329 3762622774 1346 3762622775 1345 3221225477 7 1 1") {
                            throw 'C exception dispatch changed'
                        }
                        continue
                    }
                    if ($report -ne "32771 1 32769 87 0 32771 1 32769 1 1 128 123 1723 12 172 73") {
                        throw 'exception continuation changed'
                    }
                    continue
                }
                if ($opt -eq "regions") {
                    $report = (0..15 | ForEach-Object { [BitConverter]::ToUInt32($raw,4*$_) }) -join " "
                    Write-Host "$guest regions $hash dll=$libhash record=[$report]"
                    if ($report -ne "128 2 128 32 128 2 128 4 128 2 128 32 4 4 4 4") { throw "region attributes" }
                    continue
                }
                if ($opt -eq "once") {
                    $report = (0..15 | ForEach-Object { [BitConverter]::ToUInt32($raw,4*$_) }) -join " "
                    Write-Host "$guest once $hash record=[$report]"
                    if ($report -ne "0 87 0 1460 15 0 31 19 0 31 0 4312 2 16931 0 3") { throw "initialization mismatch" }
                    continue
                }
                if ($opt -eq "guard") {
                    $report = (0..15 | ForEach-Object { [BitConverter]::ToUInt32($raw,4*$_) }) -join " "
                    Write-Host "$guest guard $hash record=[$report]"
                    if ($report -ne '0 2 0 1 4 0 2 1 1 4 0 2 0 1 4 260') { throw "guard record mismatch" }
                    continue
                }
                if ($opt -eq "pipeinfo") {
                    $report = (0..15 | ForEach-Object { [BitConverter]::ToUInt32($raw,4*$_) }) -join " "
                    Write-Host "$guest pipeinfo $hash record=[$report]"
                    if ($report -cne "13 64 64 1 13 64 64 1 12 64 64 1 535 231 121 233") { throw "pipe info changed" }
                    continue
                }
                $report = (0..7 | ForEach-Object { [BitConverter]::ToUInt64($raw,8*$_).ToString("x") }) -join ' '
                Write-Host "$guest origin $hash record=[$report]"
                if ($report -cne "e1230042 80 1 3 12345678abcdef 54321 0 1") { throw "exception record" }
            } finally {
                $memory.Dispose()
                $p.Dispose()
            }
            continue
        }
        if ($opt -in 'dll','modules','chain','visits','dynamic','stock') {
            $p = [Diagnostics.Process]::new()
            $p.StartInfo.FileName = $path
            $p.StartInfo.WorkingDirectory = Split-Path -Parent $path
            $p.StartInfo.UseShellExecute = $false
            $p.StartInfo.RedirectStandardOutput = $true
            try {
                if (!$p.Start()) { throw 'DLL probe start' }
                if (!$p.WaitForExit(6000)) { $p.Kill(); throw 'DLL probe timeout' }
                $trace = $p.StandardOutput.ReadToEnd()
                Write-Host "$guest $opt exe=$hash lib=$libhash callbacks=[$trace] exit=$($p.ExitCode)"
                if ($opt -eq 'dll') {
                    if ($p.ExitCode -ne 98 -or $trace) { throw 'math.dll' }
                } elseif ($opt -eq 'stock') {
                    if ($p.ExitCode -ne 0 -or $trace) { throw "stock DLL step $($p.ExitCode)" }
                } elseif ($opt -eq 'dynamic') {
                    if ($p.ExitCode -ne 0 -or $trace -cne 'cWaAbBjJiIkTeEdDlXgGfFYaAnNmMfFZaAbBgGfFRaASf!Fh') { throw "dynamic DLL step $($p.ExitCode)" }
                } elseif ($opt -eq 'chain') {
                    # Both Windows probes notify relay before ibhelper on
                    # thread start. The original assumption fails at 31.
                    if ($p.ExitCode -ne 31 -or $trace -cne 'aAbBcMjJiIkgGfFh') { throw 'DLL chain observation' }
                } elseif ($opt -eq 'visits') {
                    if ($p.ExitCode -ne 0 -or $trace -cne 'aAbBcVjJiIk1eEdDlXjJiIk1eEdDlYgGfFh') { throw "DLL visits step $($p.ExitCode)" }
                } elseif ($p.ExitCode -ne 0 -or $trace -cne 'aAbMiIjTdDeXfFg') { throw 'loader ordering' }
            } finally {
                $p.Dispose()
            }
            continue
        }
        if ($opt -in 'nls','rtljp','timezone','paint','blit','tls','gui','alloc','text','transfer','parallel','threads','resolver','loaded','locks','unwind','pump','sync','channel','ntstatus','sections','lifetime','veh','ordered','faults') {
            $p = Start-Process -FilePath $path -NoNewWindow -PassThru
            if (!$p.WaitForExit(5000)) { $p.Kill(); throw 'probe timeout' }
            $expected = if ($opt -eq "veh") { 2 } elseif ($opt -eq "sections") { 5 } else { 0 }
            if ($p.ExitCode -ne $expected) { throw "$opt step $($p.ExitCode)" }
            Write-Host "$guest $opt $hash passed exit=$($p.ExitCode)"
            continue
        }
        if ($opt -in 'volume','storage') {
            $dir = [IO.Directory]::CreateTempSubdirectory('inchiki-')
            $visits = if ($opt -eq 'volume') { 4 } else { 2 }
            try {
                foreach ($visit in 1..$visits) {
                    $p = [Diagnostics.Process]::new()
                    $p.StartInfo.FileName = $path
                    $p.StartInfo.WorkingDirectory = $dir.FullName
                    $p.StartInfo.UseShellExecute = $false
                    $p.StartInfo.RedirectStandardOutput = $true
                    try {
                        if (!$p.Start()) { throw 'volume start' }
                        if (!$p.WaitForExit(5000)) { $p.Kill(); throw 'volume timeout' }
                        if ($p.ExitCode -ne 0) { throw "$opt step $($p.ExitCode)" }
                        $pipe = $p.StandardOutput.BaseStream
                        if ($pipe.ReadByte() -ne $visit -or $pipe.ReadByte() -ne -1) { throw 'volume stdout' }
                        if ($opt -eq 'storage') {
                            $bytes = [IO.File]::ReadAllBytes((Join-Path $dir.FullName '保存.bin'))
                            if ([Convert]::ToHexString($bytes) -ne '41420000515A' -or $dir.GetFiles().Length -ne 1) {
                                throw 'replacement data'
                            }
                        } else {
                            $bytes = [IO.File]::ReadAllBytes((Join-Path $dir.FullName '訪問.bin'))
                            if ($bytes.Length -ne 1 -or $bytes[0] -ne $visit) { throw 'volume file' }
                        }
                    } finally {
                        $p.Dispose()
                    }
                }
                Write-Host "$commit $guest $opt $hash visits=$visits exit=0"
            } finally {
                $dir.Delete($true)
            }
            continue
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
./tests/postdoc/reference.ps1 -Guest $guest
./tests/redirect/reference.ps1 -Guest $guest
./tests/redirect/reference.ps1 -Guest $guest -Suite filechild
./tests/session/reference.ps1 -Guest $guest
./tests/session/reference.ps1 -Guest $guest -Suite pipes
./tests/session/reference.ps1 -Guest $guest -Suite duplex
if ($DisposableClipboard) {
    ./tests/session/reference.ps1 -Guest $guest -Suite clip
}
if ($DisposableRegistry) {
    ./tests/installer/reference.ps1 -Guest $guest
    ./tests/session/reference.ps1 -Guest $guest -Suite registry
    ./tests/session/reference.ps1 -Guest $guest -Suite regstate
}

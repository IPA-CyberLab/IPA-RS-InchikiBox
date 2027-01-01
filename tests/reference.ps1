# Standalone Windows reference only. Use disposable, authorized CI machines.
param([switch]$SmokeOnly, [switch]$DisposableClipboard, [switch]$DisposableRegistry)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/workspace.ps1"
$inchikiPriorTemp = Enter-InchikiWorkspace
try {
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
. "$PSScriptRoot/reference-memory.ps1"
$cpu = (Get-CimInstance Win32_Processor | Select-Object -First 1).Name
Write-Host "$($os.Caption) $($os.Version) $arch $cpu"
if (Get-NetFirewallProfile -PolicyStore ActiveStore | Where-Object Enabled -ne True) {
    throw 'Windows Firewall must be enabled'
}
& "$PSScriptRoot/shelllink.ps1"
& "$PSScriptRoot/triolaunch/reference.ps1"
$testOrder = 'exportreport','ordgap','0','z','2','3','wd0','wd1','wd2','env0','env1','env2','file','volume','storage','pathsize','locations','folders','nls','rtljp','timezone','package','bigfile'
$testOrder += 'machinever','msiver','msieight','msicurrent','fls','screenio','screenarea','screenshift','screenbytes','screenedge','screenrange','caret','caretchild','editcaret','editorigin','editpadbox','editascii','imcharacter','imlinks','imenum','imactive','msidiskargs','msidiskinit','msisourceinit','msiuirec','msiuinames','fpsqrt','fpround','movereaders','movewatch','moveidentity','copyceiling','closeflags','renamepolicy','renameopen','disposefile','autoremove','ntretire','filehandoff','copyphases','copyphaseedge','copystride','copystart','copyevents','copybrief','fontabcstock','fontabcinit','fparith','fpstack','fpimage','filechange','editfontmargins','editreset','msielevated','msimanagedinit','msiuseinit','editfont','rowfont','ctrlfont','textspace','textorigin','dcsave','fontface','fontfit','imfontinit','imfont','fontapi','imscope','imredirect','imlife','imdrop','keyconvert','keywhere','keypairs','keylabels','keycaps','keyextra','keyextent','linkcheck','msitag','msitablelist','msimask','msiclientslots','msialertfield','msimaskfield','msifilepath','msialert','msislots','msiplanslots','msichoiceref','msipid','msistates','msinames','msiimport','msiview','msicost','msitarget','msicomponent','msidiskreq','msispaceapi','msifault','msiattrset','msiattrphase','msivalid','olevalues','shortseek','syslist','listthreads','msicursor','msiphase','atomname','processview','messages','sidcheck','tokenview','sdcheck','trustee','syswide','sdstring','netlocal','policyview','popupview','serviceid','sdlength','assocslot','pathslots','shlparts','msimaint','cchrange','cchforms','cchsteps','cfglists','setupnone','keynone','ifacenone','ifacesize','setupopen','cfgempty','wtsself','wtsremote','modeshape','modebytes','modesize','dcself','ifshape','ipnotify','iporder','ipdefaults','ipinit','udpfields','udpaf','udpsize','ifname','dibcut','dibedge','dibgap','dibjoin','dibrows','dibband','dibscale','wndwait','iconextract','iconslots','iconbatch','iconruns','netstation','entryback','sdlabels','classid','factory','comfolder','jumpback','fileacl','sdrights','shellclass','faultmode','unwindbuf','threadstate','ctrlsignal','waitalarm','crtmem','crtlock','crtwrite','crtprint','unwinddepth','threadrank','zeroimage','debugdir','gscookie','gsunused','cfguard','endwalk','callret','armframes','splitwalk','langcall','langentry','ctxclear','manyframes','gspreset','gsother','gsformat','latinclass','latindir','userlevel','threadspace','stackrequest','sharedcpu','sharedtime','widereserve','lazycommit','ntclock','threadtime','threadopen','threadnames','threadcopy','packetaccess','rtladdress','rtlvectors','manywait','debugout','ntdequeue','randomapi','ntlookup','currentpeb','waitpacket','cpclass','singlejp','largeimage','ordstatus','serviceimage','appsettings','cfdispatch','cng','sspicatalog','cfslots','msiui','msitext','msiord','msishape','strprofile','scquery','wsa','tcp','net6','wsabuf','wsanotify','wsaover','sockopt','iptext','wslookup','wsname','iphelper','iproutes','ipaddresses','dns','http','msirec','msidb','aptcom','winreplace','winstring','winround','winagain','winclose','winweak','winmemory','winnum','winref','winarray','winmeta','winproperty','winempty','winbuffer','msipkg','msicab','cpucaps','endnotify','records','stock','delayreplay','delay','countbits','pixelmix','lanes','lanewidth','lanemove','laneround','laneselect','lanemath','lanecrc','lanestring','laneshift','lanebmi','flagstate','flagparts'
$testOrder += 'exportpool','ntsync','ntmem','platform','osclassic','oscurrent','vercheck','vermasks','verorder','vercondition','verlayout','fileversion','versionbounds','versionbytes','versionedge','resources','keymap','placement','windowstate','focus','rtlstrings','rtlcodes','rtlnums','rtlutf','rtlbad','shrink','ntheap','globalmem','ntkeys','ntvalues','keybounds','valueindex','keypeaks','keylayout','keylengths','keylife','subkeys','keyorder','keypersist','keytimes','syncex','bulk','raster','paint','blit','tls','gui','alloc','lockpool','text','transfer','parallel','threads','resolver','loaded','locks','unwind','pump','sync','channel','ntstatus','ownership','sections','lifetime','sharing','atomicpair','copydata','diskview','quartet','zgroup','calendar','launch','origin','real','rounds','walk','seh','resumed','filters','pipeinfo','once','guard','veh','ordered','faults','dll','regions','modules','chain','visits','dynamic','pageperm','guardload'
$installerFailures = @()
$winrtFailures = @()
foreach ($opt in $testOrder) {
    if ($opt -eq 'records') {
        ./tests/record-reference.ps1 -Auxiliary:($SmokeOnly -and !$target) -Guest $guest -Locale $locale -DisposableClipboard:$DisposableClipboard -DisposableRegistry:$DisposableRegistry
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
    if ($opt -in 'machinever','msiver','fls','screenio','screenarea','screenshift','screenbytes','screenedge','screenrange','caret','caretchild','editcaret','editorigin','editpadbox','editascii','imcharacter','imlinks','imenum','imactive','msidiskargs','msidiskinit','msisourceinit','msiuirec','msiuinames','fpsqrt','fpround','movereaders','movewatch','moveidentity','copyceiling','closeflags','renamepolicy','renameopen','disposefile','autoremove','ntretire','filehandoff','copyphases','copyphaseedge','copystride','copystart','copyevents','copybrief','fontabcstock','fontabcinit','fparith','fpstack','fpimage','filechange','editfontmargins','editreset','msielevated','msimanagedinit','msiuseinit','editfont','rowfont','ctrlfont','textspace','textorigin','dcsave','fontface','fontfit','imfontinit','imfont','fontapi','imscope','imredirect','imlife','imdrop','keyconvert','keywhere','keypairs','keylabels','keycaps','keyextra','keyextent','linkcheck','msitag','msitablelist','msimask','msiclientslots','msialertfield','msimaskfield','msifilepath','msialert','msislots','msiplanslots','msichoiceref','msipid','msistates','msinames','msiimport','msiview','msicost','msitarget','msicomponent','msidiskreq','msispaceapi','msifault','msiattrset','msiattrphase','msivalid','olevalues','shortseek','syslist','listthreads','msicursor','msiphase','atomname','processview','messages','sidcheck','tokenview','sdcheck','trustee','syswide','sdstring','netlocal','policyview','popupview','serviceid','sdlength','assocslot','pathslots','shlparts','msimaint','cchrange','cchforms','cchsteps','cfglists','setupnone','keynone','ifacenone','ifacesize','setupopen','cfgempty','wtsself','wtsremote','modeshape','modebytes','modesize','dcself','ifshape','ipnotify','iporder','ipdefaults','ipinit','udpfields','udpaf','udpsize','ifname','dibcut','dibedge','dibgap','dibjoin','dibrows','dibband','dibscale','wndwait','iconextract','iconslots','iconbatch','iconruns','netstation','entryback','sdlabels','classid','factory','comfolder','jumpback','fileacl','sdrights','shellclass','faultmode','unwindbuf','threadstate','ctrlsignal','waitalarm','crtmem','crtlock','crtwrite','crtprint','unwinddepth','threadrank','zeroimage','debugdir','gscookie','gsunused','cfguard','endwalk','callret','armframes','splitwalk','langcall','langentry','ctxclear','manyframes','gspreset','gsother','gsformat','latinclass','latindir','userlevel','threadspace','stackrequest','sharedcpu','sharedtime','widereserve','lazycommit','ntclock','threadtime','threadopen','threadnames','threadcopy','packetaccess','rtladdress','rtlvectors','manywait','debugout','ntdequeue','randomapi','ntlookup','currentpeb','waitpacket','cpclass','singlejp','largeimage','ordstatus','serviceimage','appsettings','cfdispatch','cng','sspicatalog','cfslots','msiui','msitext','msiord','msishape','strprofile','scquery','wsa','tcp','net6','wsabuf','wsanotify','wsaover','sockopt','iptext','wslookup','wsname','iphelper','iproutes','ipaddresses','dns','http','msirec','msidb','aptcom','winreplace','winstring','winround','winagain','winclose','winweak','winmemory','winnum','winref','winarray','winmeta','winproperty','winempty','winbuffer','msipkg','msicab','cpucaps','countbits','pixelmix','lanes','lanewidth','lanemove','laneround','laneselect','lanemath','lanecrc','lanestring','laneshift','lanebmi','flagstate','flagparts') {
        $folder = "tests/$opt"
        $name = "$guest.exe"
    }
    if ($opt -in "file","volume","storage","pathsize","locations","folders") { $folder = "tests/$opt"
        $name = "$guest.exe"
    }
    if ($opt -in 'nls','rtljp','timezone','package','bigfile','ntsync','ntmem','platform','osclassic','oscurrent','vercheck','vermasks','verorder','vercondition','verlayout','fileversion','versionbounds','versionbytes','versionedge','resources','keymap','placement','windowstate','focus','rtlstrings','rtlcodes','rtlnums','rtlutf','rtlbad','shrink','ntheap','globalmem','ntkeys','ntvalues','keybounds','valueindex','keypeaks','keylayout','keylengths','keylife','subkeys','keyorder','keypersist','keytimes','syncex','bulk','raster','paint','blit','tls','gui','alloc','lockpool','text','transfer','parallel','threads','resolver','loaded','locks','unwind','pump','sync','channel','ntstatus','ownership','sections','lifetime','sharing','atomicpair','copydata','diskview','quartet','zgroup','calendar','origin','real','rounds','walk','seh','resumed','filters','pipeinfo','once','guard','veh','ordered','faults') {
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
    if ($opt -eq 'endnotify') {
        $folder = 'tests/endnotify'
        $name = "$guest/client.exe"
        $lib = "$guest/IBEnd.dll"
        $libhash = (Get-FileHash "$folder/$lib" -Algorithm SHA256).Hash.ToLowerInvariant()
        if ((Get-Content "$folder/SHA256SUMS") -cnotcontains "$libhash  $lib") { throw $lib }
    }
    if ($opt -in 'delayreplay','delay') {
        $folder = 'tests/delay'
        $name = if ($opt -eq 'delay') { "$guest/client.exe" } else { "$guest/replay.exe" }
        $lib = "$guest/IBNotes.dll"
        $libhash = (Get-FileHash "$folder/$lib" -Algorithm SHA256).Hash.ToLowerInvariant()
        if ((Get-Content "$folder/SHA256SUMS") -cnotcontains "$libhash  $lib") { throw $lib }
    }
    if ($opt -eq 'stock') {
        $folder = 'tests/stock'
        $name = "$guest/depot.exe"
        $lib = "$guest/IBStock.dll"
        $libhash = (Get-FileHash "$folder/$lib" -Algorithm SHA256).Hash.ToLowerInvariant()
        if ((Get-Content "$folder/SHA256SUMS") -cnotcontains "$libhash  $lib") { throw $lib }
    }
    if ($opt -eq "gui") { $name = "$guest-self.exe" }
    if ($opt -in 'msieight','msicurrent') {
        $folder = 'tests/msiver'
        $name = "$guest-$($opt.Substring(3)).exe"
    }
    if ($opt -in 'osclassic','oscurrent') {
        $folder = 'tests/osversion'
        $name = "$guest-$($opt.Substring(2)).exe"
    }
    $manifest = 'SHA256SUMS'
    if ($opt -eq 'ordgap') {
        $folder = 'tests/ordgap'
        $name = "$guest/client.exe"
        $lib = "$guest/IBOrdGap.dll"
        $libhash = (Get-FileHash "$folder/$lib" -Algorithm SHA256).Hash.ToLowerInvariant()
        if ((Get-Content "$folder/SHA256SUMS") -cnotcontains "$libhash  $lib") { throw $lib }
    }
    if ($opt -in 'exportpool','exportreport') {
        $folder = 'tests/exportpool'
        $name = "$guest/client.exe"
        if ($opt -eq 'exportreport') {
            $manifest = 'REPORT.sha256'
            $name = "$guest/report.exe"
        }
        $lib = "$guest/IBMany.dll"
        $libhash = (Get-FileHash "$folder/$lib" -Algorithm SHA256).Hash.ToLowerInvariant()
        if ((Get-Content "$folder/SHA256SUMS") -cnotcontains "$libhash  $lib") { throw $lib }
    }
    if ($opt -in 'pageperm','guardload') {
        $folder = "tests/$opt"
        $name = "$guest/client.exe"
        $lib = if ($opt -eq 'guardload') { "$guest/IBGuard.dll" } else { "$guest/IBProtect.dll" }
        $libhash = (Get-FileHash "$folder/$lib" -Algorithm SHA256).Hash.ToLowerInvariant()
        if ((Get-Content "$folder/SHA256SUMS") -cnotcontains "$libhash  $lib") { throw $lib }
    }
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
        if ($opt -in 'msidb','msipkg','msicab') {
            # CREATE_NEW and query the guest's own file read-only. For
            # msipkg, use only a restricted session that ignores machine
            # state. No installation, sequence execution or registration.
            $dir = Join-Path $env:TEMP ([guid]::NewGuid().ToString('N'))
            $work = New-Item -ItemType Directory -Path $dir -ErrorAction Stop
            $p = Start-Process -FilePath $path -WorkingDirectory $work.FullName -NoNewWindow -PassThru
            try {
                if (!$p.WaitForExit(10000)) { $p.Kill(); throw 'MSI query timeout' }
                Write-Host "$guest $opt $hash MSI database exit=$($p.ExitCode)"
                if ($p.ExitCode -ne 0) { throw 'MSI query comparison' }
                [IO.Directory]::Delete($work.FullName, $false)
            } finally { $p.Dispose() }
            continue
        }
        if ($opt -in 'aptcom','winreplace') {
            # No COM server, object activation or registry updates.
            $p = Start-Process -FilePath $path -NoNewWindow -PassThru
            try {
                if (!$p.WaitForExit(10000)) { $p.Kill(); throw 'COM apartment timeout' }
                Write-Host "$guest $opt $hash COM apartment exit=$($p.ExitCode)"
                if ($p.ExitCode -ne 0) { throw 'COM apartment comparison' }
            } finally { $p.Dispose() }
            continue
        }
        if ($opt -eq 'msirec') {
            # In-memory MSI records only, no product or package operations.
            $p = Start-Process -FilePath $path -NoNewWindow -PassThru
            try {
                if (!$p.WaitForExit(10000)) { $p.Kill(); throw 'MSI record comparison timeout' }
                Write-Host "$guest $opt $hash MSI record exit=$($p.ExitCode)"
                if ($p.ExitCode -ne 0) { throw 'MSI record comparison' }
            } finally { $p.Dispose() }
            continue
        }
        if ($opt -eq 'entryback') {
            foreach ($mode in @('single','private')) {
                $p = [Diagnostics.Process]::new()
                try {
                    $p.StartInfo.FileName = $path
                    $p.StartInfo.UseShellExecute = $false
                    $p.StartInfo.RedirectStandardOutput = $true
                    if ($mode -eq 'private') { $p.StartInfo.Arguments = 'private' }
                    if (!$p.Start()) { throw 'PE entry start' }
                    if (!$p.WaitForExit(8000)) { $p.Kill(); throw 'PE entry timeout' }
                    $output = $p.StandardOutput.ReadToEnd()
                    Write-Host "$guest $opt $hash mode=$mode stdout=$output exit=$($p.ExitCode)"
                    if ($mode -eq 'single') {
                        if ($p.ExitCode -ne 73 -or $output -cne '') { throw 'PE return' }
                    } elseif ($p.ExitCode -ne 61 -or $output -cne 'worker') {
                        throw 'Secondary thread after PE return'
                    }
                } finally { $p.Dispose() }
            }
            continue
        }
        if ($opt -in 'wsa','tcp','net6','wsabuf','wsanotify','wsaover','sockopt','iptext','wslookup','wsname','iphelper','iproutes','ipaddresses','dns','http') {
            if ($opt -eq 'sockopt') {
                foreach ($state in 'T0','T1','T2','T3','U0','U1','U2','U3') {
                    $probe = Start-Process -FilePath $path -ArgumentList $state -NoNewWindow -PassThru
                    try {
                        if (!$probe.WaitForExit(8000)) { $probe.Kill(); throw 'IPv6 option timeout' }
                        Write-Host "$guest $opt $hash IPV6_V6ONLY state=$state exit=$($probe.ExitCode)"
                        if ($probe.ExitCode -ne 0) { throw 'IPV6_V6ONLY result width or value' }
                    } finally { $probe.Dispose() }
                }
            }
            # No peer arguments and no non-loopback addresses on Windows.
            $p = Start-Process -FilePath $path -NoNewWindow -PassThru
            try {
                if (!$p.WaitForExit(8000)) { $p.Kill(); throw 'Winsock local probe timeout' }
                Write-Host "$guest $opt $hash Winsock loopback exit=$($p.ExitCode)"
                if ($p.ExitCode -ne 0) { throw 'Winsock local probe' }
            } finally { $p.Dispose() }
            continue
        }
        if ($opt -in 'msiattrphase','msivalid') {
            $remaining = if ($opt -eq 'msivalid') { 30 } else { 27 }
            # One package session per process. No sequence execution.
            foreach ($case in 0..9) {
                $p = [Diagnostics.Process]::new()
                $d = [IO.Directory]::CreateTempSubdirectory('inchiki-phase-')
                $file = Join-Path $d.FullName 'PrivateAttributes.msi'
                try {
                    $p.StartInfo.FileName = $path
                    $p.StartInfo.UseShellExecute = $false
                    $p.StartInfo.RedirectStandardOutput = $true
                    $p.StartInfo.WorkingDirectory = $d.FullName
                    $p.StartInfo.Arguments = "parent$case"
                    if (!$p.Start()) { throw 'Feature phase comparison start' }
                    if (!$p.WaitForExit(20000)) {
                        $p.Kill()
                        $p.WaitForExit()
                        throw "Feature phase comparison timeout $case"
                    }
                    $values = $p.StandardOutput.ReadToEnd()
                    Write-Host "$guest $opt-$case $hash $values exit=$($p.ExitCode)"
                    if ($p.ExitCode -ne 0 -or $values -cnotmatch ('^' + $case + '(?:,[0-9]{1,10}){' + $remaining + '}$')) {
                        throw "Feature phase comparison $case"
                    }
                    $phash = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant()
                    if ((Get-Content 'tests/msipkg/PACKAGES.sha256') -cnotcontains "$phash  $guest/Files.msi") {
                        throw 'Feature phase package hash'
                    }
                } finally {
                    $p.Dispose()
                    [IO.File]::Delete($file)
                    $d.Delete()
                }
            }
            continue
        }
        if ($opt -in 'msiver','msieight','msicurrent','fls','screenio','screenarea','screenshift','screenbytes','screenedge','screenrange','caret','caretchild','editcaret','editorigin','editpadbox','editascii','imcharacter','imlinks','imenum','imactive','msidiskargs','msidiskinit','msisourceinit','msiuirec','msiuinames','fpsqrt','fpround','movereaders','movewatch','moveidentity','copyceiling','closeflags','renamepolicy','renameopen','disposefile','autoremove','ntretire','filehandoff','copyphases','copyphaseedge','copystride','copystart','copyevents','copybrief','fontabcstock','fontabcinit','fparith','fpstack','fpimage','filechange','editfontmargins','editreset','msielevated','msimanagedinit','msiuseinit','editfont','rowfont','ctrlfont','textspace','textorigin','dcsave','fontface','fontfit','imfontinit','imfont','fontapi','imscope','imredirect','imlife','imdrop','keyconvert','keywhere','keypairs','keylabels','keycaps','keyextra','keyextent','linkcheck','msitag','msitablelist','msimask','msiclientslots','msialertfield','msimaskfield','msifilepath','msialert','msislots','msiplanslots','msichoiceref','msipid','msistates','msinames','msiimport','msiview','msicost','msitarget','msicomponent','msidiskreq','msispaceapi','msifault','msiattrset','winstring','winround','winagain','winclose','winweak','winmemory','winnum','winref','winarray','winmeta','winproperty','winempty','winbuffer','olevalues','shortseek','syslist','listthreads','msicursor','msiphase','atomname','processview','messages','sidcheck','tokenview','sdcheck','trustee','syswide','sdstring','netlocal','policyview','popupview','serviceid','sdlength','assocslot','pathslots','shlparts','msimaint','cchrange','cchforms','cchsteps','cfglists','setupnone','keynone','ifacenone','ifacesize','setupopen','cfgempty','wtsself','wtsremote','modeshape','modebytes','modesize','dcself','ifshape','ipnotify','iporder','ipdefaults','ipinit','udpfields','udpaf','udpsize','ifname','dibcut','dibedge','dibgap','dibjoin','dibrows','dibband','dibscale','wndwait','iconextract','iconslots','iconbatch','iconruns','netstation','entryback','sdlabels','classid','factory','comfolder','jumpback','fileacl','sdrights','shellclass','faultmode','unwindbuf','threadstate','ctrlsignal','waitalarm','crtmem','crtlock','crtwrite','crtprint','unwinddepth','threadrank','zeroimage','debugdir','gscookie','gsunused','cfguard','endwalk','callret','armframes','splitwalk','langcall','langentry','ctxclear','manyframes','gspreset','gsother','gsformat','latinclass','latindir','userlevel','threadspace','stackrequest','sharedcpu','sharedtime','widereserve','lazycommit','ntclock','threadtime','threadopen','threadnames','threadcopy','packetaccess','rtladdress','rtlvectors','manywait','debugout','ntdequeue','randomapi','ntlookup','currentpeb','waitpacket','cpclass','singlejp','largeimage','ordstatus','serviceimage','appsettings','cfdispatch','cng','sspicatalog','cfslots','msiui','msitext','msiord','msishape','strprofile') {
            # Report bounded comparisons from our fixtures. Package tests
            # create their own MSI and never call an install action.
            $attrDir = $null
            $replaceDir = $null
            $p = [Diagnostics.Process]::new()
            try {
                $p.StartInfo.FileName = $path
                $p.StartInfo.UseShellExecute = $false
                $p.StartInfo.RedirectStandardOutput = $true
                if ($opt -in 'filechange','copybrief','copyevents','copyphases','copyphaseedge','copystride','copystart','filehandoff','movereaders','movewatch','moveidentity','copyceiling','closeflags','renamepolicy','renameopen','disposefile','autoremove','ntretire') {
                    $replaceDir = [IO.Directory]::CreateTempSubdirectory('inchiki-save-')
                    $p.StartInfo.WorkingDirectory = $replaceDir.FullName
                }
                if ($opt -eq 'msiattrset') {
                    $attrDir = [IO.Directory]::CreateTempSubdirectory('inchiki-attr-')
                    $attrFile = Join-Path $attrDir.FullName 'PrivateAttributes.msi'
                    $p.StartInfo.WorkingDirectory = $attrDir.FullName
                    $p.StartInfo.Arguments = 'parent'
                }
                if ($opt -in 'iconextract','iconslots','iconbatch','iconruns') {
                    # Only a hash-pinned, data-only image. Execute the probe,
                    # never the .exe named by its argument.
                    $badge = "tests/msibadge/$guest/Badge.exe"
                    $dataHash = (Get-FileHash $badge -Algorithm SHA256).Hash.ToLowerInvariant()
                    if ((Get-Content 'tests/msibadge/SHA256SUMS') -cnotcontains "$dataHash  $guest/Badge.exe") {
                        throw 'icon image hash'
                    }
                    $p.StartInfo.WorkingDirectory = (Resolve-Path "tests/msibadge/$guest").Path
                    $p.StartInfo.Arguments = '.\Badge.exe'
                    Write-Host "$guest icon image $dataHash"
                }
                if (!$p.Start()) { throw 'Installer environment probe start' }
                if (!$p.WaitForExit(20000)) { $p.Kill(); throw 'Installer environment timeout' }
                $reported = $p.StandardOutput.ReadToEnd()
                Write-Host "$guest $opt $hash $reported exit=$($p.ExitCode)"
                $pattern = if ($opt -eq 'msiui') {
                    '^initial=\d+ previous=\d+ level=\d+ modes=\d+ info=\d+ filtered=\d+ replace=\d+ user=\d+ remove=\d+ quiet=\d+ calls=\d+ matched=\d+ order=\d+ restore=\d+$'
                } elseif ($opt -eq 'msidiskargs') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){15}$'
                } elseif ($opt -eq 'msidiskinit') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){39}$'
                } elseif ($opt -eq 'msisourceinit') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){35}$'
                } elseif ($opt -eq 'msiuirec') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){36}$'
                } elseif ($opt -eq 'msishape') {
                    '^quiet=[x0-9_?./\[\]]+ info=[x0-9_?./\[\]]+ again=[x0-9_?./\[\]]+ user=[x0-9_?./\[\]]+ two=[x0-9_?./\[\]]+ plain=[x0-9_?./\[\]]+$'
                } elseif ($opt -eq 'gsformat') {
                    '^initialized=1 high-clear=1 checks=2$'
                } elseif ($opt -eq 'userlevel') {
                    if ($guest -eq 'aarch64') {
                        '^value=0 exceptions=0 code=0 args=0 flags=0$'
                    } else { '^value=3 exceptions=0 code=0 args=0 flags=0$' }
                } elseif ($opt -eq 'stackrequest') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){82}$'
                } elseif ($opt -eq 'threadspace') {
                    '^reserve=[01][01]1 commit=[01]11$'
                } elseif ($opt -eq 'sharedcpu') {
                    '^flags=64 diff=\d+ lse=[01] size=\d+ kind=\d+ initial=\d+$'
                } elseif ($opt -eq 'sharedtime') {
                    '^elapsed=1 utc=1 split=1 wide=1 exports=[01]{4}$'
                } elseif ($opt -eq 'widereserve') {
                    '^regions=2 pages=5 preserved=1 zero=1$'
                } elseif ($opt -eq 'lazycommit') {
                    '^commit=32MiB pages=4 split=1 joined=1 zero=1$'
                } elseif ($opt -eq 'ntclock') {
                    '^frequency=1 monotonic=1 optional=1 preserved=1 cpu=1$'
                } elseif ($opt -eq 'threadtime') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){46}$'
                } elseif ($opt -eq 'threadopen') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){25}$'
                } elseif ($opt -eq 'threadnames') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){35}$'
                } elseif ($opt -eq 'threadcopy') {
                    '^owner=1 alias=1 wait=1 restricted=1 exited=57$'
                } elseif ($opt -eq 'packetaccess') {
                    '^query=1(?: (?:![0-9a-f]{1,8}|\??[0-9a-f]{1,8}/[0-9a-f]{1,8}/[0-9a-f]{1,8})){15}$'
                } elseif ($opt -eq 'rtladdress') {
                    '^sizes=4 timeout=258 wake=3 preserved=1 invalid=\d+$'
                } elseif ($opt -eq 'rtlvectors') {
                    '^first=12(?:3)? second=12(?:3)? removed=6$'
                } elseif ($opt -eq 'manywait') {
                    '^waiting=5 yields=1500 total=215$'
                } elseif ($opt -eq 'debugout') {
                    '^debugger=0 wide=\d+ ansi=\d+$'
                } elseif ($opt -eq 'ntdequeue') {
                    '^unchanged=[01] poll=258 timer=258 posts=2 status=separate closed=1$'
                } elseif ($opt -eq 'randomapi') {
                    '^batches=3 distinct=1 bounds=1$'
                } elseif ($opt -eq 'ntlookup') {
                    '^nt=40/[01]{40} kernel=40/[01]{40} base=40/[01]{40}$'
                } elseif ($opt -eq 'currentpeb') {
                    '^current=1 image=1 threads=2 error=preserved$'
                } elseif ($opt -eq 'waitpacket') {
                    '^create=\d+ idle=\d+ busy=\d+ consumed=\d+ done=\d+ cancel=\d+ pending=\d+ remove=\d+ queued=[01] timer=\d+$'
                } elseif ($opt -eq 'cpclass') {
                    '^next=[0-9/]+ next=[0-9/]+ next=[0-9/]+ signs=[0-9,]+$'
                } elseif ($opt -eq 'singlejp') {
                    '^single=196 c1=[0-9]+(?:,[0-9]+){16} c2=[0-9]+(?:,[0-9]+){16} c4=[0-9]+(?:,[0-9]+){16}$'
                } elseif ($opt -eq 'latindir') {
                    '^dir=[0-9]+/[0-9a-f]{123} flags=[0-9]+/[0-9a-f]{492}$'
                } elseif ($opt -eq 'latinclass') {
                    '^weighted=[0-9]+ latin=[0-9a-f]{288} extra=[0-9a-f]{81}$'
                } elseif ($opt -eq 'strprofile') {
                    '^len=4,4,0,0 cmp=[0-3]{14} c1=[0-9,]+ c4=[0-9,]+ zero=[0-9,]+ bad=[0-9,]+$'
                } elseif ($opt -eq 'fls') {
                    '^initial=[0-9]+ valid=[0-9]+ return=[0-9]+ exit=[0-9]+ all=[0-9]+ calls=[0-9]+ caller=[0-9]+ observed=[0-9]+ invalid=[0-9,]+$'
                } elseif ($opt -eq 'linkcheck') {
                    '^unicode=(?:[0-9]{1,3},){4}[0-9]{1,3}$'
                } elseif ($opt -eq 'keyconvert') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){126}$'
                } elseif ($opt -eq 'keyextent') {
                    '^[0-9]{1,5}(?:,[0-9]{1,5}){59}$'
                } elseif ($opt -eq 'keylabels') {
                    '^(?:-|(?:[0-9a-f]{4}){1,38})(?:,(?:-|(?:[0-9a-f]{4}){1,38})){71}$'
                } elseif ($opt -eq 'keycaps') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){111}$'
                } elseif ($opt -eq 'keyextra') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){143}$'
                } elseif ($opt -eq 'keypairs') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){97}$'
                } elseif ($opt -eq 'keywhere') {
                    '^[01](?:,[0-9]{1,10}){20}$'
                } elseif ($opt -eq 'renameopen') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){99}$'
                } elseif ($opt -eq 'movewatch') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){23}$'
                } elseif ($opt -eq 'moveidentity') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){63}$'
                } elseif ($opt -eq 'movereaders') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){89}$'
                } elseif ($opt -eq 'copyceiling') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){11}$'
                } elseif ($opt -eq 'closeflags') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){159}$'
                } elseif ($opt -eq 'disposefile') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){59}$'
                } elseif ($opt -eq 'autoremove') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){32}$'
                } elseif ($opt -eq 'ntretire') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){12}$'
                } elseif ($opt -eq 'filehandoff') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){31}$'
                } elseif ($opt -eq 'copyphaseedge') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){39}$'
                } elseif ($opt -eq 'copyphases') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){43}$'
                } elseif ($opt -in 'copystart','copystride','renamepolicy') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){71}$'
                } elseif ($opt -eq 'copyevents') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){99}$'
                } elseif ($opt -eq 'copybrief') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){79}$'
                } elseif ($opt -eq 'fontabcstock') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){76}$'
                } elseif ($opt -eq 'fontabcinit') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){33}$'
                } elseif ($opt -in 'fparith','fpround','fpsqrt') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){47}$'
                } elseif ($opt -eq 'fpstack') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){41}$'
                } elseif ($opt -eq 'msielevated') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){11}$'
                } elseif ($opt -eq 'fpimage') {
                    '^[01](?:,[01]){11}$'
                } elseif ($opt -eq 'filechange') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){44}$'
                } elseif ($opt -eq 'editfontmargins') {
                    '^[0-9]{1,5}(?:,[0-9]{1,5}){119}$'
                } elseif ($opt -eq 'editreset') {
                    '^[01](?:,[01]){167}$'
                } elseif ($opt -eq 'msimanagedinit') {
                    '^[0-9]{1,10},[01](?:,[0-9]{1,10},[01]){3}$'
                } elseif ($opt -eq 'msiuseinit') {
                    '^[0-9]{1,10},[01],[01],[0-9]{1,10},[01],[01]$'
                } elseif ($opt -eq 'editfont') {
                    '^[01](?:,[01]){32}$'
                } elseif ($opt -eq 'rowfont') {
                    '^[01](?:,[01]){47}$'
                } elseif ($opt -eq 'ctrlfont') {
                    '^[01](?:,[01]){55}$'
                } elseif ($opt -eq 'textspace') {
                    '^[01](?:,[01]){53}$'
                } elseif ($opt -eq 'textorigin') {
                    '^[01](?:,[01]){110}$'
                } elseif ($opt -eq 'dcsave') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){36}$'
                } elseif ($opt -eq 'fontface') {
                    '^[01](?:,[01]){97}$'
                } elseif ($opt -eq 'fontfit') {
                    '^[01](?:,[0-9]{1,10}){73}$'
                } elseif ($opt -eq 'imfontinit') {
                    '^[01](?:,[01]){49}$'
                } elseif ($opt -eq 'imfont') {
                    '^[01](?:,[0-9]{1,10}){41}$'
                } elseif ($opt -eq 'fontapi') {
                    '^[01](?:,[0-9]{1,10}){75}$'
                } elseif ($opt -eq 'imscope') {
                    '^[01](?:,[0-9]{1,10}){44}$'
                } elseif ($opt -eq 'imlife') {
                    '^[01](?:,[0-9]{1,10}){55}$'
                } elseif ($opt -in 'imredirect','imdrop') {
                    '^[0-9]{1,2}(?:,[1-4][0-5][0-4][0-4]){4,64}$'
                } elseif ($opt -eq 'imenum') {
                    '^[01],[01],[01](?:,[0-9]{1,10}){25}$'
                } elseif ($opt -eq 'imactive') {
                    '^[0-9]{1,2},[0-9]{1,2},[0-9]{1,10},[0-9]{1,2}(?:,[1-6][0-4][0-4][0-4]){6,64}$'
                } elseif ($opt -eq 'imlinks') {
                    # The reference image may not provide an input context.
                    '^(?:[01],0|[01],1(?:,[0-3]){37})$'
                } elseif ($opt -eq 'imcharacter') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){32}$'
                } elseif ($opt -eq 'editascii') {
                    '^[0-9]{1,3}(?:,[0-9]{1,3}){94}$'
                } elseif ($opt -eq 'editpadbox') {
                    '^[0-9]{1,5}(?:,[0-9]{1,5}){119}$'
                } elseif ($opt -eq 'editorigin') {
                    '^[0-9]{1,5}(?:,[0-9]{1,5}){83}$'
                } elseif ($opt -eq 'editcaret') {
                    '^[01](?:,[01]){145}$'
                } elseif ($opt -eq 'caretchild') {
                    '^[01](?:,[0-9]{1,10}){139}$'
                } elseif ($opt -eq 'caret') {
                    '^[01](?:,[0-9]{1,10}){154}$'
                } elseif ($opt -eq 'screenrange') {
                    '^(?:(?:unavailable|page)=[0-9]{1,10}|(?:932|65001)(?:,[0-9]{1,10}){112})$'
                } elseif ($opt -eq 'screenedge') {
                    '^(?:unavailable=[0-9]{1,10}|[0-9]{1,10}(?:,[0-9]{1,10}){97})$'
                } elseif ($opt -eq 'screenbytes') {
                    '^(?:(?:unavailable|page)=[0-9]{1,10}|(?:932|65001)(?:,[0-9]{1,10}){71})$'
                } elseif ($opt -eq 'screenshift') {
                    '^(?:unavailable=[0-9]{1,10}|(?:[01],[0-9]{1,10},[A-Za-z.?]{28},){6}[0-9]{1,5},[0-9]{1,5})$'
                } elseif ($opt -eq 'screenarea') {
                    '^(?:unavailable=[0-9]{1,10}|[0-9]{1,10}(?:,[0-9]{1,10}){73})$'
                } elseif ($opt -eq 'screenio') {
                    '^cp=[0-9]+,[0-9]+ redirect=[0-9,]+ (?:unavailable=[0-9]+|file=[0-9]+ mode=[0-9]+ cursor=[0-9,]+ row=[0-9,]+ attr=[0-9,]+ lf=[0-9,]+ wrap=[0-9,]+ edge=[0-9]+ jp=[0-9,]+ wide=[0-9,]+ closed=[0-9,]+)$'
                } elseif ($opt -eq 'msitablelist') {
                    '^tables=[0-9]/[a-zA-Z0-9,]+ columns=[0-9]/[a-zA-Z0-9,]+ props=[A-Za-z0-9,]+ count=[0-9]+$'
                } elseif ($opt -eq 'msifilepath') {
                    '^before=[0-9]+,[0-9](?: [a-z]+=[0-9]+,[0-9]){8}$'
                } elseif ($opt -eq 'msimaskfield') {
                    '^zero=[0-9]+/[A-Za-z0-9_,. -]*(?: [a-z]+=[0-9]+/[A-Za-z0-9_,. -]*){15}$'
                } elseif ($opt -eq 'msimask') {
                    '^digit=[0-9]+/[A-Za-z0-9_,. -]*(?: [a-z]+=[0-9]+/[A-Za-z0-9_,. -]*){15}$'
                } elseif ($opt -in 'msialert','msialertfield') {
                    '^quiet=[0-9,]+ error=[0-9,]+ warn=[0-9,]+ filtered=[0-9,]+ zero=[0-9,]+$'
                } elseif ($opt -eq 'msitag') {
                    '^int=[0-9,]+ user=[0-9,]+ zero=[0-9,]+ neg=[0-9,]+ num=[0-9,]+ text=[0-9,]+ empty=[0-9,]+$'
                } elseif ($opt -eq 'msinames') {
                    '^before=[0-9,]+ init=[0-9]+ during=[0-9,]+ files=[0-9]+ final=[0-9]+ feature=[0-9,]+ component=[0-9,]+ missing=[0-9,]+ absent=[0-9,]+ target=[0-9,]+ source=[0-9,]+$'
                } elseif ($opt -eq 'msistates') {
                    '^before=[0-3]{7}(?:,[0-3]{7}){7} initialized=[0-3]{7}(?:,[0-3]{7}){7} files=[0-3]{7}(?:,[0-3]{7}){7} final=[0-3]{7}(?:,[0-3]{7}){7}$'
                } elseif ($opt -eq 'msipid') {
                    '^empty=[0-9]+/[A-Za-z0-9_,. -]*(?: [a-z]+=[0-9]+/[A-Za-z0-9_,. -]*){11}$'
                } elseif ($opt -eq 'msichoiceref') {
                    '^before=[0-9,]+ init=[0-9]+ during=[0-9,]+ files=[0-9]+ final=[0-9]+ feature=[0-9,]+ component=[0-9,]+ missing=[0-9,]+ conditions=[0-9,]+$'
                } elseif ($opt -eq 'msiclientslots') {
                    '^slots=[0-9]+(?:,[0-9]+){15}$'
                } elseif ($opt -eq 'msiplanslots') {
                    '^slots=[0-9]+(?:,[0-9]+){31}$'
                } elseif ($opt -eq 'msislots') {
                    '^slots=[0-9]+(?:,[0-9]+){63}$'
                } elseif ($opt -eq 'msiimport') {
                    '^record=4109,2,26085,26412$'
                } elseif ($opt -eq 'msiview') {
                    '^refresh=[0-9,]+ seek=[0-9,]+ next=[0-9,]+ miss=[0-9,]+ check=[0-9,]+ duplicate=[0-9,]+ missing=[0-9,]+ fresh=[0-9,]+$'
                } elseif ($opt -eq 'msispaceapi') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){75}$'
                } elseif ($opt -eq 'msifault') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){55}$'
                } elseif ($opt -eq 'msidiskreq') {
                    '^[0-9]{1,10},[0-9]{1,10}(?:/[0-9]{1,10},[0-9]{1,10}){23}$'
                } elseif ($opt -eq 'msiattrset') {
                    '^[0-9]{1,10},[0-9]{1,3}(?:/[0-9]{1,10},[0-9]{1,3}){10}$'
                } elseif ($opt -eq 'msicomponent') {
                    '^[0-9]{1,10},[0-9]{1,10}(?:/[0-9]{1,10},[0-9]{1,10}){16}$'
                } elseif ($opt -eq 'msitarget') {
                    '^[0-9]{1,10},[0-9]{1,2}(?:/[0-9]{1,10},[0-9]{1,2}){4}$'
                } elseif ($opt -eq 'msicost') {
                    '^before=[0-9]+ old=[0-9,]+ init=[0-9]+ progress=[0-9]+ files=[0-9]+ final=[0-9]+ complete=[0-9]+ target=[0-9,]+ source=[0-9,]+ current=[0-9,]+ unknown=[0-9,]+ small=[0-9,]+ missing=[0-9]+$'
                } elseif ($opt -eq 'winround') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){128}$'
                } elseif ($opt -eq 'winagain') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){78}$'
                } elseif ($opt -eq 'winclose') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){37}$'
                } elseif ($opt -eq 'winweak') {
                    '^[0-9]{1,3},[a-zA-Z0-9.<>`_\[\]-]{1,100}(?:,[0-9]{1,10}){15}$'
                } elseif ($opt -eq 'winmemory') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){27}$'
                } elseif ($opt -eq 'winnum') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){335}$'
                } elseif ($opt -eq 'winref') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){15}$'
                } elseif ($opt -eq 'winarray') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){22}$'
                } elseif ($opt -eq 'winmeta') {
                    '^(?:[0-9]{1,10},[0-9]{1,2},(?:[0-9a-f]{32},){0,16}[0-9]{1,10},[01],){3}[0-9]{1,10},[0-9]{1,2},(?:[0-9a-f]{32},){0,16}[0-9]{1,10},[01](?:,[0-9]{1,10}){6}$'
                } elseif ($opt -eq 'winproperty') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){46}$'
                } elseif ($opt -eq 'winempty') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){20}$'
                } elseif ($opt -eq 'winbuffer') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){26}$'
                } elseif ($opt -eq 'winstring') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){20}$'
                } elseif ($opt -eq 'olevalues') {
                    '^bstr=4,8,3 variant=8,16392,21 ids=2,4,5,6,7,8,9,10,149,150$'
                } elseif ($opt -eq 'shortseek') {
                    '^end=[0-9,]+ neg=[0-9,]+ begin=[0-9,]+ edge=[0-9,]+ over=[0-9,]+ high=[0-9,]+ back=[0-9,]+ invalid=[0-9,]+ absent=[0-9,]+ aliases=[01] need=[0-9,]+$'
                } elseif ($opt -eq 'syslist') {
                    '^outside=[0-2] debug=[01] empty=[0-9,]+ one=[0-9,]+ three=[0-9,]+ pop=[0-9,]+ flush=[0-9,]+ last=[0-9,]+$'
                } elseif ($opt -eq 'listthreads') {
                    '^slist producers=2 entries=256 remaining=0$'
                } elseif ($opt -eq 'msicursor') {
                    '^a=[0-9,]+ b=[0-9,]+ refresh=[0-9,]+ seek=[0-9,]+ miss=[0-9,]+ check=[0-9,]+ duplicate=[0-9,]+ absent=[0-9,]+ fresh=[0-9,]+$'
                } elseif ($opt -eq 'msiphase') {
                    '^start=[0-9,]+ init=[0-9,]+ files=[0-9,]+ final=[0-9,]+ other=[0-9,]+ level=[0-9,]+$'
                } elseif ($opt -eq 'atomname') {
                    '^short=[0-9,]+ absent=[0-9,]+ numeric=[0-9]+ range=[0-9,]+$'
                } elseif ($opt -eq 'processview') {
                    '^priority=[01] current=499500 stale=[0-9]+$'
                } elseif ($opt -eq 'messages') {
                    '^insert=[0-9,]+ module=[0-9,]+ alloc=[0-9,]+ va=[0-9,]+ ignore=[0-9,]+ ansi=[0-9,]+ short=[0-9,]+ absent=[0-9,]+$'
                } elseif ($opt -eq 'sidcheck') {
                    '^probe=[0-9,]+ group=[0-9,]+ name=[0-9,]+$'
                } elseif ($opt -eq 'tokenview') {
                    '^user=valid type=1 world=1 privilege=23$'
                } elseif ($opt -eq 'sdcheck') {
                    '^acl=2,52 flags=4102 relative=100 absolute=40$'
                } elseif ($opt -eq 'trustee') {
                    '^count=2 modes=3,1$'
                } elseif ($opt -eq 'syswide') {
                    '^[0-9]+,[0-9]+,[0-9]+(/[0-9]+,[0-9]+,[0-9]+){5}$'
                } elseif ($opt -eq 'sdstring') {
                    '^bytes=[0-9]+ text=[0-9]+ canonical=[01]$'
                } elseif ($opt -eq 'netlocal') {
                    '^preserved=64 sum=7392$'
                } elseif ($opt -eq 'policyview') {
                    '^mapped=5,6,1313,259$'
                } elseif ($opt -eq 'popupview') {
                    '^enum=3 timeout-calls=3 zero=0$'
                } elseif ($opt -eq 'serviceid') {
                    '^log=1231231 miss=[0-9]+ directory=[A-Za-z]+$'
                } elseif ($opt -eq 'sdlength') {
                    '^[0-9]+,[0-9]+(/[0-9]+,[0-9]+){9}$'
                } elseif ($opt -eq 'assocslot') {
                    '^wide=[0-9]+ ansi=[0-9]+$'
                } elseif ($opt -eq 'pathslots') {
                    '^[0-9]{1,4},[0-9]{1,4}(/[0-9]{1,4},[0-9]{1,4}){31}$'
                } elseif ($opt -in 'msimaint','msiuinames') {
                    '^[0-9]{1,3},[0-9]{1,3}(/[0-9]{1,3},[0-9]{1,3}){7}$'
                } elseif ($opt -eq 'iconslots') {
                    '^2,[0-4],[0-4]/2,[0-4],[0-4]/2,[0-4],1/2,1,[0-4]$'
                } elseif ($opt -eq 'iconbatch') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){93}$'
                } elseif ($opt -eq 'iconruns') {
                    '^[0-9]{1,10}(?:,[0-5]){8}(?:/[0-9]{1,10}(?:,[0-5]){8}){7}$'
                } elseif ($opt -eq 'iconextract') {
                    '^1,1,2,1,1,0(?:,[0-9]{1,10}){36}$'
                } elseif ($opt -eq 'wndwait') {
                    '^8,25$'
                } elseif ($opt -eq 'dibscale') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){24}(?:/[0-9]{1,10}(?:,[0-9]{1,10}){24}){3}$'
                } elseif ($opt -eq 'dibband') {
                    '^[0-9]{1,5}(?:,[0-9]{1,5}){3}(?:/[0-9]{1,5}(?:,[0-9]{1,5}){3}){3}$'
                } elseif ($opt -eq 'udpsize') {
                    '^[0-9]{1,10},[01](?:,[0-9]{1,10},[01]){19}$'
                } elseif ($opt -eq 'udpaf') {
                    '^[0-9]{1,10},[01](?:/[0-9]{1,10},[01]){31}$'
                } elseif ($opt -eq 'udpfields') {
                    '^[0-9]{1,10},[01],[0-4],[0-4](?:/[0-9]{1,10},[01],[0-4],[0-4]){13}$'
                } elseif ($opt -eq 'ipinit') {
                    '^168,[0fux]{168}/168,[0fux]{168}$'
                } elseif ($opt -eq 'iporder') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){53}$'
                } elseif ($opt -eq 'ipnotify') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){41}$'
                } elseif ($opt -eq 'ipdefaults') {
                    '^[01](?:,[0-9]{1,3}){4},[01]/[01](?:,[0-9]{1,3}){4},[01](?:/[0-9]{1,10}(?:,[01]){5}){2}$'
                } elseif ($opt -eq 'ifname') {
                    '^[0-9]{1,10},[0-9]{1,10}(?:,[01]){5}(?:,[0-9]{1,10}){4},[01]$'
                } elseif ($opt -eq 'ifshape') {
                    '^[0-9]{1,10}(?:,[01]){9}(?:/[0-9]{1,10}(?:,[01]){9}){2}$'
                } elseif ($opt -eq 'dibjoin') {
                    '^[0-9]{1,10},[0-9]{1,2}(?:/[0-9]{1,10},[0-9]{1,2}){71}$'
                } elseif ($opt -eq 'dibgap') {
                    '^[0-9]{1,10},[0-9]{1,2}(?:/[0-9]{1,10},[0-9]{1,2}){47}$'
                } elseif ($opt -eq 'dibcut' -or $opt -eq 'dibedge') {
                    '^[0-9]{1,10},[0-9]{1,8}(?:/[0-9]{1,10},[0-9]{1,8}){23}$'
                } elseif ($opt -eq 'modesize') {
                    '^[01],[0-9]{1,5},[0-9]{1,3},[01],[0-9]{1,5},[0-9]{1,3}(?:/[01],[0-9]{1,5},[0-9]{1,3},[01],[0-9]{1,5},[0-9]{1,3}){23}$'
                } elseif ($opt -eq 'dibrows') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){26}(?:/[0-9]{1,10}(?:,[0-9]{1,10}){26}){2}$'
                } elseif ($opt -eq 'dcself') {
                    '^[01](?:,[01]){13}(?:/[01](?:,[01]){13}){5}$'
                } elseif ($opt -eq 'modebytes') {
                    '^[01],[01](?:/[01](?:,[0-9]{1,10}){4},[01](?:,[0-9]{1,10}){4}){4}$'
                } elseif ($opt -eq 'modeshape') {
                    '^[01](?:,[01]){13}$'
                } elseif ($opt -eq 'wtsremote') {
                    '^[01](?:/[01],[0-9]{1,10},[0-9]{1,10},[01]){8}$'
                } elseif ($opt -eq 'wtsself') {
                    '^[01],[0-9]{1,10},[01](?:/[01],[0-9]{1,10},[0-9]{1,10},[01]){4}$'
                } elseif ($opt -eq 'cfgempty') {
                    '^[0-9]{1,3},[0-9]{1,10},[0-9]{1,3},[01](?:/[0-9]{1,3},[0-9]{1,10},[0-9]{1,3},[01]){11}$'
                } elseif ($opt -eq 'setupopen') {
                    '^[0-9]{1,10}(?:,[0-9]{1,10}){21}$'
                } elseif ($opt -eq 'ifacesize') {
                    '^55,0,56,1(?:/55,0,56,1){5}$'
                } elseif ($opt -eq 'ifacenone') {
                    '^87,1,1(?:/87,1,1){3}(?:/55,0,1){2}$'
                } elseif ($opt -eq 'keynone') {
                    '^87,1,1(?:/87,1,1){3}$'
                } elseif ($opt -eq 'setupnone') {
                    '^[0-9]{1,10},[01](?:,[0-9]{1,10}){3}(?:/[0-9]{1,10},[01](?:,[0-9]{1,10}){3}){5}$'
                } elseif ($opt -eq 'cfglists') {
                    '^[0-9]{1,3},[0-9]{1,10},[0-9]{1,3},[01]{3}(/[0-9]{1,3},[0-9]{1,10},[0-9]{1,3},[01]{3}){15}$'
                } elseif ($opt -eq 'cchsteps') {
                    '^(?:0[A-Za-z.:?*_-]*|![0-9]{1,10})(?:/(?:0[A-Za-z.:?*_-]*|![0-9]{1,10})){54}$'
                } elseif ($opt -eq 'cchforms') {
                    '^(?:0[A-Za-z.:?*_-]*|![0-9]{1,10})(?:/(?:0[A-Za-z.:?*_-]*|![0-9]{1,10})){39}$'
                } elseif ($opt -eq 'cchrange') {
                    '^[0-4]{9}(/[0-4]{9}){44}$'
                } elseif ($opt -eq 'shlparts') {
                    '^[0-9]{1,3}(,[0-9]{1,3}){7}(/[0-9]{1,3}(,[0-9]{1,3}){7}){17}$'
                } elseif ($opt -eq 'netstation') {
                    '^join=[0-9]+ workstation=[0-9]+$'
                } elseif ($opt -eq 'sdlabels') {
                    '^(?:[0-9]+,[0-9]+,[0-3]|[fp][0-9]+)(?:/(?:[0-9]+,[0-9]+,[0-3]|[fp][0-9]+)){9}$'
                } elseif ($opt -eq 'classid') {
                    '^bad=[0-9]+ shell=[0-9]+(?: id=\{[A-Fa-f0-9-]{36}\})?$'
                } elseif ($opt -eq 'factory') {
                    '^register=[0-9]+(?: made=1 denied=1 refs=1)?$'
                } elseif ($opt -eq 'comfolder') {
                    '^attributes=[0-9]+ folder=[01] activate=[0-9]+$'
                } elseif ($opt -eq 'jumpback') {
                    '^calls=[0-9]+ action=[0-9]+ clean=[0-9]+ value=[01] flags=[0-9]+ resumed=[01]$'
                } elseif ($opt -eq 'fileacl') {
                    '^owner=1 group=1 dacl=1 handle=1 missing=2$'
                } elseif ($opt -eq 'sdrights') {
                    '^[0-9]+,[0-9]+,[0-9]+(/[0-9]+,[0-9]+,[0-9]+){9}$'
                } elseif ($opt -eq 'shellclass') {
                    '^get=[0-9]+( lock=[0-9]+ make=[0-9]+)?$'
                } elseif ($opt -eq 'faultmode') {
                    '^process=1 thread=1 wer=[0-9]+( set=[0-9]+ read=[0-9]+ noheap=[01])?$'
                } elseif ($opt -eq 'unwindbuf') {
                    '^calls=[0-9]+ action=[0-9]+ clean=[0-9]+ value=[01] flags=[0-9]+ resumed=[01] function=[0-9]+ stack=[0-9]+ result=[01] cf=[0-9]+$'
                } elseif ($opt -eq 'threadstate') {
                    '^nested=2 context=1 waited=1 exit=73$'
                } elseif ($opt -eq 'ctrlsignal') {
                    '^add=[01] remove=[01]$'
                } elseif ($opt -eq 'waitalarm') {
                    '^manual=1 auto=1 period=2 rights=1 cancel=1$'
                } elseif ($opt -eq 'crtmem') {
                    '^order=12 memory=1 errno=42$'
                } elseif ($opt -eq 'crtlock') {
                    '^stdout=1 stderr=2 handle=1$'
                } elseif ($opt -eq 'crtwrite') {
                    '^XYab elements=2$'
                } elseif ($opt -eq 'crtprint') {
                    '^fmt=-0000042/0x2a/18446744073709551615/\[abc  \]/%/Z/007/end! va=  35/FE/-9/012/0/xy/6/7/8/9$'
                } elseif ($opt -eq 'unwinddepth') {
                    '^[0-9]+,[0-9]+(/[0-9]+,[0-9]+){4}$'
                } elseif ($opt -eq 'threadrank') {
                    '^levels=127 entered=1 exit=73$'
                } elseif ($opt -eq 'zeroimage') {
                    '^bytes=41943040 sum=30$'
                } elseif ($opt -eq 'debugdir') {
                    '^records=1 bytes=36 age=1$'
                } elseif ($opt -eq 'gscookie') {
                    '^size=320 flags=0 initialized=0$'
                } elseif ($opt -eq 'gsunused') {
                    '^size=320 flags=2048 initialized=0$'
                } elseif ($opt -eq 'cfguard') {
                    '^indirect=2 args=8 sum=324$'
                } elseif ($opt -eq 'callret') {
                    if ($guest -eq 'aarch64') { '^clean=1 skip=0$' } else { '^clean=1 skip=(0|16)$' }
                } elseif ($opt -eq 'endwalk') {
                    '^body=1 restore=1 return=1 tail=1$'
                } elseif ($opt -eq 'armframes') {
                    '^calls=2 walks=2 returns=2$'
                } elseif ($opt -eq 'splitwalk') {
                    '^return=1 stack=1 nonvolatile=1$'
                } elseif ($opt -eq 'langcall') {
                    '^handlers=4 order=7373$'
                } elseif ($opt -eq 'langentry') {
                    '^entries=2 handler=local data=1237066519$'
                } elseif ($opt -eq 'ctxclear') {
                    if ($guest -eq 'aarch64') { '^walks=4 ordinary=3 exact=0$' } else { '^walks=4 ordinary=0 exact=0$' }
                } elseif ($opt -eq 'manyframes') {
                    '^rows=24576 calls=5 gaps=5 walks=5$'
                } elseif ($opt -eq 'gspreset') {
                    '^changed=1 checks=2$'
                } elseif ($opt -eq 'gsother') {
                    '^changed=0 checks=2$'
                } elseif ($opt -eq 'largeimage') {
                    '^dense=17956864 zero=33554432 call=82$'
                } elseif ($opt -eq 'ordstatus') {
                    '^miss=127,182,87/127,182,87/127,182,87$'
                } elseif ($opt -eq 'appsettings') {
                    '^major=10 aware=1 context=2 v2=1 v1=0 controls=6\.[0-9]+\.[0-9]+\.[0-9]+ malformed=[0-9]+$'
                } elseif ($opt -eq 'serviceimage') {
                    '^dense=26738688 scratch=262144 workers=117,467$'
                } elseif ($opt -eq 'cfdispatch') {
                    '^dispatch-slot=1 indirect=2 args=8 sum=324$'
                } elseif ($opt -eq 'cng') {
                    '^SHA256 ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad a52d159f262b2c6ddb724a61840befc36eb30c88877a4030b65cbe86298449c9 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855$'
                } elseif ($opt -eq 'sspicatalog') {
                    '^Negotiate=\d+/\d+/\d+/\d+ NTLM=\d+/\d+/\d+/\d+ Kerberos=\d+/\d+/\d+/\d+ unknown=\d+$'
                } elseif ($opt -eq 'cfslots') {
                    '^reserved=5 call=79$'
                } elseif ($opt -eq 'msiord') {
                    '^8=(?:Msi[a-zA-Z0-9]+|none)(?:,[0-9]+=(?:Msi[a-zA-Z0-9]+|none)){28}$'
                } elseif ($opt -eq 'msitext') {
                    '^info=[a-z0-9_?NRT.\[\]#/\-]+ user=[a-z0-9_?NRT.\[\]#/\-]+ text=[a-z0-9_?NRT.\[\]#/\-]+ plain=[a-z0-9_?NRT.\[\]#/\-]+$'
                } else { '^VersionNT=[0-9]+ VersionNT64=[0-9]+ .* gate=1$' }
                if ($opt -in 'msiord','msislots','msiplanslots','msistates','msichoiceref','msinames') {
                    if ($reported -cne (Get-Content "$folder/observed.txt")) {
                        throw "MSI reference comparison $opt"
                    }
                }
                if ($opt -in 'pathslots','shlparts','msimaint','msiuinames','cchrange','cchforms','cchsteps','setupnone' -and $reported -cne (Get-Content "$folder/server.txt")) {
                    throw "$opt record differs from the Server 2025 x64 comparison"
                }
                if ($opt -eq 'msiuirec') {
                    # The ANSI match for U+3042 depends on the machine code page.
                    # Other fields must agree with the observed server callback.
                    $refFields = (Get-Content -Raw "$folder/server.txt").Trim().Split(',')
                    $uiFields = $reported.Split(',')
                    if ($uiFields.Length -ne 37 -or $uiFields[25] -notin '128','640') {
                        throw "Unexpected ANSI UI callback record"
                    }
                    $uiFields[25] = $refFields[25]
                    if (($uiFields -join ',') -cne ($refFields -join ',')) {
                        throw "Unexpected installer UI callback record"
                    }
                }
                if ($opt -in 'filechange','msiuseinit','msimanagedinit','msielevated','msisourceinit','msidiskinit','msidiskargs','ipnotify','iporder','udpsize' -and $reported -cne (Get-Content "$folder/runtime.txt")) {
                    throw "$opt record differs from the Linux comparison"
                }
                if ($opt -eq 'wtsremote') {
                    # Session IDs and protocol can differ by host. The size of
                    # the WTSIsRemoteSession BOOLEAN is independent of them.
                    $fields = $reported.Split('/')
                    if ($fields[4] -cnotmatch '^1,0,1,[01]$' -or $fields[8] -cnotmatch '^1,0,1,[01]$') {
                        throw 'Expected a one-byte WTSIsRemoteSession result for A and W'
                    }
                }
                if ($opt -eq 'wtsself' -and $reported -cne (Get-Content "$folder/runtime.txt")) {
                    throw 'Process, PEB and WTS session identity comparison'
                }
                if ($opt -in 'keynone','setupopen','cfgempty' -and $reported -cne (Get-Content "$folder/runtime.txt")) {
                    throw 'Private device property comparison'
                }
                # All four batches include dimensions and sampled pixel colors.
                if ($opt -in 'iconextract','iconslots','iconbatch','iconruns' -and $reported -cne (Get-Content "$folder/windows.txt")) {
                    throw "Icon extraction comparison for $opt"
                }
                if ($opt -eq 'cfglists') {
                    # The comparison OS varied the two spare bytes after
                    # a one-character empty list. Keep the raw log intact.
                    $observedLists = $reported -split '/'
                    $expectedLists = (Get-Content "$folder/server.txt") -split '/'
                    if ($observedLists.Count -ne 16 -or $expectedLists.Count -ne 16) {
                        throw 'Device interface list record length'
                    }
                    for ($index = 0; $index -lt 16; $index++) {
                        $left = $observedLists[$index]
                        $right = $expectedLists[$index]
                        if ($right -ceq '0,1,0,100' -and $left -cmatch '^0,1,0,1[01]{2}$') { continue }
                        if ($left -cne $right) { throw "Device interface list mismatch at $index" }
                    }
                }
                if ($opt -eq 'latinclass' -and $reported -cne (Get-Content "$folder/observed.txt")) {
                    throw "Latin character classification $opt"
                }
                if ($opt -eq 'msishape') {
                    # Both shapes contain literal brackets. Match the envelope
                    # independently of which behavior the current OS produced.
                    $plain = 'quiet=0/x_[1]/x_79/ info=1/x_[1]/x_79/x_79 again=1/x_[1]/x_81/x_81 user=1/x_[1]/x_81/x_81 two=1/[2]/42/42 plain=1/x/x/x'
                    $prefixed = 'quiet=0/??_[1]?x_[1]/??_79?x_79/ info=1/??_[1]?x_[1]/??_79?x_79/??_79?x_79 again=1/??_[1]???_[1]?x_[1]/??_81???_81?x_81/??_81???_81?x_81 user=1/x_[1]/x_81/x_81 two=1/??_[1]?[2]/??_81?42/??_81?42 plain=1/??_[1]?x/??_81?x/??_81?x'
                    if ($plain -cnotmatch $pattern -or $prefixed -cnotmatch $pattern -or
                        ($plain + '!') -cmatch $pattern) {
                        throw 'MSI record output pattern'
                    }
                }
                if ($p.ExitCode -ne 0 -or $reported -cnotmatch $pattern) {
                    # Independent, private fixtures. Retain each result and fail the
                    # group together. Timeouts and hash errors still abort immediately.
                    if ($opt -in 'winmeta','winproperty','winarray','winref','winnum','winmemory','winweak','winclose','winagain','winround') {
                        $winrtFailures += $opt
                    } elseif ($opt -in 'msidiskreq','msispaceapi','msifault','msiattrset') {
                        $installerFailures += $opt
                    } else {
                        throw "Reference comparison failed for $opt (exit $($p.ExitCode))"
                    }
                }
                if ($opt -eq 'msiattrset' -and !$p.ExitCode) {
                    $packageHash = (Get-FileHash -LiteralPath $attrFile -Algorithm SHA256).Hash.ToLowerInvariant()
                    if ((Get-Content 'tests/msipkg/PACKAGES.sha256') -cnotcontains "$packageHash  $guest/Files.msi") {
                        throw 'Attribute probe package hash'
                    }
                    Write-Host "$guest attribute comparison package $packageHash"
                }
                if ($opt -eq 'msiattrset' -and $installerFailures.Count) {
                    throw "Installer comparisons failed for $($installerFailures -join ', ')"
                }
            } finally {
                $p.Dispose()
                if ($null -ne $replaceDir) {
                    foreach ($name in '新しい文書.txt','ib-report.txt','ib-draft.tmp','ib-before.bak','copy-from.bin','copy-to.bin','from.bin','to.bin','引渡.bin','part.bin','done.bin','追記.bin','記録.bin','世代.bin','auto.bin','retire.bin','in.bin','taken.bin','locked.bin','new.bin','source.dat','target.dat') {
                        [IO.File]::Delete((Join-Path $replaceDir.FullName $name))
                    }
                    if ($opt -eq 'filehandoff') {
                        foreach ($leaf in 'one','two') {
                            $folder = Join-Path $replaceDir.FullName $leaf
                            if ([IO.Directory]::Exists($folder)) {
                                [IO.File]::Delete((Join-Path $folder 'child'))
                                [IO.Directory]::Delete($folder)
                            }
                        }
                    }
                    $replaceDir.Delete()
                }
                if ($null -ne $attrDir) {
                    [IO.File]::Delete($attrFile)
                    $attrDir.Delete()
                }
            }
            continue
        }
        if ($opt -eq 'machinever') {
            # Only read the documented machine version profile. No HKLM changes.
            $p = [Diagnostics.Process]::new()
            try {
                $p.StartInfo.FileName = $path
                $p.StartInfo.UseShellExecute = $false
                $p.StartInfo.RedirectStandardOutput = $true
                if (!$p.Start()) { throw 'Machine version probe start' }
                if (!$p.WaitForExit(8000)) { $p.Kill(); throw 'Machine version probe timeout' }
                $reported = $p.StandardOutput.ReadToEnd()
                $expected = "$($os.Version).$($version.UBR)"
                Write-Host "$guest $opt $hash reported=$reported expected=$expected exit=$($p.ExitCode)"
                if ($p.ExitCode -ne 0 -or $reported -cne $expected) { throw 'Machine version comparison' }
            } finally { $p.Dispose() }
            continue
        }
        if ($opt -eq 'scquery') {
            # Only the published prerequisites and a private nonexistent name.
            # Never install, start, stop or modify a service on a reference host.
            $names = 'Dnscache','iphlpsvc','netprofm','WinHttpAutoProxySvc','msiserver','IBoxAbsent-F64A19D5'
            $p = [Diagnostics.Process]::new()
            try {
                $p.StartInfo.FileName = $path
                $p.StartInfo.Arguments = $names -join ' '
                $p.StartInfo.UseShellExecute = $false
                $p.StartInfo.RedirectStandardOutput = $true
                if (!$p.Start()) { throw 'Service status probe start' }
                if (!$p.WaitForExit(8000)) { $p.Kill(); throw 'Service status probe timeout' }
                $unavailable = 0
                foreach ($serviceName in $names) {
                    $row = $p.StandardOutput.ReadLine()
                    if ($row -cnotmatch ('^' + $serviceName + ' (state [1-7]|(open|query)-error [1-9][0-9]{0,9})$')) {
                        throw 'Service status probe record'
                    }
                    if ($row -cne "$serviceName state 4") { $unavailable++ }
                    Write-Host "$guest scquery $hash $row"
                }
                if ($p.ExitCode -ne $unavailable -or !$p.StandardOutput.EndOfStream -or
                    $row -cne 'IBoxAbsent-F64A19D5 open-error 1060') {
                    throw 'Service status probe result'
                }
            } finally { $p.Dispose() }
            continue
        }
        if ($opt -eq 'cpucaps') {
            $p = [Diagnostics.Process]::new()
            $p.StartInfo.FileName = $path
            $p.StartInfo.UseShellExecute = $false
            $p.StartInfo.RedirectStandardOutput = $true
            try {
                if (!$p.Start()) { throw 'CPU probe start' }
                if (!$p.WaitForExit(6000)) { $p.Kill(); throw 'CPU probe timeout' }
                $record = $p.StandardOutput.ReadToEnd()
                Write-Host "$guest cpucaps $hash report=[$record] exit=$($p.ExitCode)"
                if ($p.ExitCode -ne 0 -or $record.Length -ne 48 -or $record -cnotmatch '^[0-9a-f]{48}$') {
                    throw 'CPU feature or counter probe'
                }
                $frequency = [Convert]::ToUInt64($record.Substring(16,16),16)
                $counter = [Convert]::ToUInt64($record.Substring(32,16),16)
                if (!$frequency -or (($guest -eq 'aarch64') -ne ($counter -gt 0))) { throw 'frequency' }
            } finally {
                $p.Dispose()
            }
            continue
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
        if ($opt -in 'bulk','countbits','pixelmix','lanes','lanewidth','lanemove','laneround','laneselect','lanemath','lanecrc','lanestring','laneshift','lanebmi') {
            if ($opt -in 'countbits','pixelmix','lanes','lanewidth','lanemove','laneround','laneselect','lanemath','lanecrc','lanestring','laneshift','lanebmi') {
                $vectors = Get-Content "$folder/vectors.txt"
                $bytes = [Convert]::FromHexString($vectors[0])
                $answer = [Convert]::FromHexString($vectors[1])
                if ($opt -eq 'pixelmix') {
                    if ($bytes.Length -ne 771 -or $answer.Length -ne 2313) { throw 'pixelmix vectors' }
                } elseif ($opt -in 'lanes','lanewidth','lanemove','laneround','laneselect','lanemath','lanecrc','lanestring','laneshift','lanebmi') {
                    if ($bytes.Length -ne 256 -or $answer.Length -ne 2944) { throw "$opt vectors" }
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
                if ($opt -eq 'lanebmi' -and $guest -eq 'x86_64' -and $p.ExitCode -eq 77 -and !$received.Length) {
                    Write-Host "$guest $opt $hash unverified (CPU missing BMI1 or BMI2) exit=77"
                    continue
                }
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
                            if ($trace -cne 'BBDBDAC-CA--BDAC-CA--DCDDACB--AB-DACB--AB-') { throw "$opt order $trace" }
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
        if ($opt -in 'dll','modules','chain','visits','dynamic','pageperm','guardload','exportpool','exportreport','ordgap','stock','endnotify','delayreplay','delay') {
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
                } elseif ($opt -eq 'endnotify') {
                    if ($p.ExitCode -ne 71 -or $trace -cne 'amd') { throw 'nested process termination' }
                } elseif ($opt -eq 'delayreplay') {
                    if ($p.ExitCode -ne 0 -or $trace -cne 'shAnrconnnhnD-hAnrconnnhnDe') { throw 'saved delay thunk' }
                } elseif ($opt -eq 'delay') {
                    if ($guest -eq 'x86_64') {
                        if ($p.ExitCode -ne 0 -or $trace -cne 'shAnronnnhnD-hAnronnnhnDe') { throw 'delay load' }
                    } elseif ($p.ExitCode -ne 54 -or $trace -cne 'shAn') { throw 'repeated ARM64 delay thunk' }
                } elseif ($opt -eq 'ordgap') {
                    if ($p.ExitCode -ne 0 -or
                        $trace -cne 'miss=127,87,182,182,0,182/127,87,182,182,0,182') {
                        throw "Sparse ordinal comparison $($p.ExitCode)"
                    }
                    if ($env:GITHUB_ACTIONS -eq 'true') {
                        Write-Host "::notice title=Sparse ordinal comparison::$guest $trace"
                    }
                } elseif ($opt -eq 'exportreport') {
                    # The old client stops at its assumed ordinal error.
                    # Measure it on both passes and require all successful calls.
                    if ($p.ExitCode -ne 0 -or
                        $trace -cne 'miss=127,182,182/127,182,182 exports=72 total=11520') {
                        throw "Export name and ordinal report $($p.ExitCode)"
                    }
                    if ($env:GITHUB_ACTIONS -eq 'true') {
                        Write-Host "::notice title=Ordinal comparison::$guest $trace"
                    }
                } elseif ($opt -eq 'exportpool') {
                    # Keep the original failed assertion reproducible. Do
                    # not remove it or count it as a successful second pass.
                    if ($p.ExitCode -ne 14 -or $trace) { throw "Original ordinal assertion $($p.ExitCode)" }
                } elseif ($opt -eq 'guardload') {
                    if ($p.ExitCode -ne 0 -or $trace -cne 'two=1 high-clear=1 new=1') {
                        throw "Guarded DLL step $($p.ExitCode)"
                    }
                } elseif ($opt -eq 'pageperm') {
                    if ($p.ExitCode -ne 0 -or $trace) { throw "PE protection step $($p.ExitCode)" }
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
        if ($opt -in 'nls','rtljp','timezone','paint','blit','tls','gui','alloc','lockpool','text','transfer','parallel','threads','resolver','loaded','locks','unwind','pump','sync','channel','ntstatus','sections','lifetime','veh','ordered','faults') {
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
            try {
                $measured = [Inchiki.ReferenceMemory]::Read($p.SafeHandle)
                if ($measured -gt 0) { $peak = $measured }
                else { Write-Warning "$name peak working set unavailable" }
            } catch {
                Write-Warning "$name peak working set unavailable: $($_.Exception.Message)"
            }
            Write-Host "$commit`t$guest`t$($os.Version)`treference`t$name`t$hash`t$hex`t$stdout`t$($p.ExitCode)`t$ns`t$peak"
            $p.Dispose()
        }
    } finally {
        foreach ($rule in $rules) { Remove-NetFirewallRule -Name $rule.Name }
    }
}
if ($winrtFailures.Count) { throw "WinRT comparisons failed for $($winrtFailures -join ', ')" }
if ($installerFailures.Count) { throw 'Installer comparison failure' }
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
} finally {
    Exit-InchikiWorkspace $inchikiPriorTemp
}

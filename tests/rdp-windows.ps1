# Observe the unmodified inbox client's public-mode connection to a single-use
# local observer. No dialogs are accepted. No certificates or policies are installed.
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/workspace.ps1"
$prior = Enter-InchikiWorkspace
$work = $null
try {
    if ($env:GITHUB_ACTIONS -ne 'true' -or $env:GITHUB_EVENT_NAME -ne 'push' -or
        $env:RUNNER_ENVIRONMENT -ne 'github-hosted') {
        throw 'Requires a disposable hosted reference runner'
    }
    if (Get-NetFirewallProfile -PolicyStore ActiveStore | Where-Object Enabled -ne True) {
        throw 'Windows Firewall must be enabled'
    }
    $native = [Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString()
    $client = Join-Path ([Environment]::SystemDirectory) 'mstsc.exe'
    if (!(Test-Path -LiteralPath $client -PathType Leaf)) {
        Write-Host 'mstsc absent on this Windows image, comparison unverified'
        return
    }
    $version = (Get-Item -LiteralPath $client).VersionInfo.FileVersion
    $digest = (Get-FileHash -LiteralPath $client -Algorithm SHA256).Hash
    Write-Host "mstsc host=$native version=$version sha256=$digest"
    Write-Host "mstsc environment interactive=$([Environment]::UserInteractive) sessionZero=$([Diagnostics.Process]::GetCurrentProcess().SessionId -eq 0)"
    & "$PSScriptRoot/rdp-policy.ps1"
    $suffix = [Guid]::NewGuid().ToString('N')
    $work = (New-Item -ItemType Directory -Path (Join-Path $env:TEMP "rdp-$suffix")).FullName
    # Check the same CRLF settings and optional launcher as the Windows
    # package. Never open an SSH connection in a reference Windows job.
    $file = Join-Path $work 'InchikiBox.rdp'
    $raw = [IO.File]::ReadAllText((Join-Path $PWD 'deploy/InchikiBox.rdp'))
    $text = $raw -replace "\r?\n", "`r`n"
    [IO.File]::WriteAllText($file, $text, [Text.Encoding]::ASCII)
    $tallFile = Join-Path $work 'InchikiBox-768.rdp'
    $tallText = $text.Replace('desktopheight:i:432','desktopheight:i:768')
    [IO.File]::WriteAllText($tallFile, $tallText, [Text.Encoding]::ASCII)
    $launcher = Join-Path $work 'Open-InchikiBox.ps1'
    Copy-Item -LiteralPath 'deploy/Open-InchikiBox.ps1' -Destination $launcher
    if ((Get-FileHash -LiteralPath $launcher -Algorithm SHA256).Hash -ne
        '192c66b733de763fb0e955d733e6b0eb77e3e1c927769a3c3c2bd0384e5d1516') {
        throw 'Unexpected test launcher'
    }
    $helper = Join-Path $work 'Start-InchikiBox.ps1'
    Copy-Item -LiteralPath 'deploy/Start-InchikiBox.ps1' -Destination $helper
    if ((Get-FileHash -LiteralPath $helper -Algorithm SHA256).Hash -ne
        '3be894e5540736282a98a50df8a80d6269902bdf7d178d910f8a3cb4881f86ed') {
        throw 'Unexpected administrator command'
    }
    $adminTest = Join-Path $PSScriptRoot 'rdp-control.ps1'
    & $adminTest -Directory $work
    $powershell = Join-Path ([Environment]::SystemDirectory) 'WindowsPowerShell\v1.0\powershell.exe'
    if (Test-Path -LiteralPath $powershell -PathType Leaf) {
        & $powershell -NoLogo -NoProfile -NonInteractive -File $adminTest -Directory $work
        if ($LASTEXITCODE) { throw 'Windows PowerShell command test failed' }
    } else { Write-Host 'Windows PowerShell absent, legacy engine unverified' }
    $example = '/home/admin/demo/build/rdp.1234AbCd/rdp'
    & $launcher -CheckOnly -Login 'operator@linux.example' -Socket $example
    & $launcher -CheckOnly -Login 'operator@127.0.0.1' -Socket ($example.Replace('/rdp.', '/link.'))
    # Only the validated address can differ. The base file is never edited.
    & {
        . $launcher -CheckOnly -Login 'operator@127.0.0.1' -Socket $example
        if ((New-InchikiSessionFile) -cne $file) { throw 'Unexpected default file' }
        if ((@(Get-InchikiForwardArgs) -join ' ') -cne
            ('-4 -N -T -F none -p 22 -o BatchMode=yes -o ForwardAgent=no -o StrictHostKeyChecking=yes ' +
             '-o UpdateHostKeys=no -o ExitOnForwardFailure=yes -o ConnectTimeout=15 -L 127.0.0.1:13389:' +
             $example + ' operator@127.0.0.1')) { throw 'Unexpected default SSH arguments' }
    }
    & {
        . $launcher -CheckOnly -Login 'operator@127.0.0.1' -Socket $example -SshPort 2222 -LocalPort 13390
        if (@(Get-ChildItem -LiteralPath $work -Filter '*.rdp').Count -ne 2) { throw 'CheckOnly wrote a file' }
        $alternate = New-InchikiSessionFile
        $other = New-InchikiSessionFile
        if ($alternate -eq $other -or [IO.Path]::GetDirectoryName($alternate) -cne $work -or
            [IO.Path]::GetDirectoryName($other) -cne $work -or
            [IO.Path]::GetFileName($alternate) -cnotmatch '^InchikiBox-13390-[0-9a-f]{32}\.rdp$' -or
            [IO.File]::ReadAllText($file) -cne $text -or
            [IO.File]::ReadAllText($alternate) -cne $text.Replace(':13389',':13390') -or
            [IO.File]::ReadAllText($other) -cne [IO.File]::ReadAllText($alternate)) {
            throw 'Unexpected alternate port file'
        }
        [IO.File]::Delete($alternate)
        [IO.File]::Delete($other)
        $opts = @(Get-InchikiForwardArgs)
        if ($opts[5] -cne '-p' -or $opts[6] -cne '2222' -or
            $opts[-2] -cne ('127.0.0.1:13390:' + $example) -or $opts[-1] -cne 'operator@127.0.0.1') {
            throw 'Unexpected non-default port arguments'
        }
    }
    & {
        . $launcher -CheckOnly -Login 'operator@127.0.0.1' -Socket $example -Tall
        if ((New-InchikiSessionFile) -cne $tallFile -or (Get-InchikiSettings) -cne $tallText) {
            throw 'Wrong 1024 by 768 settings'
        }
        . $launcher -CheckOnly -Login 'operator@127.0.0.1' -Socket $example -Tall -LocalPort 13391
        $sessionFile = New-InchikiSessionFile
        try {
            if ([IO.File]::ReadAllText($sessionFile) -cne $tallText.Replace(':13389',':13391')) {
                throw 'Wrong large desktop port'
            }
        } finally { [IO.File]::Delete($sessionFile) }
    }
    [IO.File]::AppendAllText($tallFile, 'x')
    $rejected = $false
    try { & $launcher -CheckOnly -Tall -Login 'operator@127.0.0.1' -Socket $example }
    catch { $rejected = $_.Exception.Message -eq 'Unexpected RDP client settings.' }
    if (!$rejected) { throw 'Accepted a changed desktop file' }
    [IO.File]::WriteAllText($tallFile, $tallText, [Text.Encoding]::ASCII)
    foreach ($invalid in @(@{SshPort=0},@{SshPort=65536},@{LocalPort=1023},@{LocalPort=65536},
        @{SshPort='22 -v'},@{LocalPort='13390:invalid'})) {
        $refused = $false
        try { & $launcher -CheckOnly -Login 'operator@127.0.0.1' -Socket $example @invalid }
        catch [Management.Automation.ParameterBindingException] { $refused = $true }
        if (!$refused) { throw 'Expected invalid port rejection' }
    }
    Write-Host 'Windows launcher checked alternate session files, both ports and invalid inputs'
    # Exercise the exact launcher probe without creating a listener. Its
    # write consumes the first 19 bytes, then reads the synthetic response.
    & {
        . $launcher -CheckOnly -Login 'operator@127.0.0.1' -Socket $example
        [byte[]]$response = 3,0,0,19,14,208,0,0,0,0,0,3,0,8,0,1,0,0,0
        foreach ($case in 'valid','empty','short','wrong','trailing') {
            $test = [IO.MemoryStream]::new()
            try {
                $test.SetLength(19)
                $test.Position = 19
                if ($case -eq 'short') { $test.Write($response,0,18) }
                elseif ($case -eq 'wrong') { $test.Write([byte[]]::new(19),0,19) }
                elseif ($case -ne 'empty') { $test.Write($response,0,19) }
                if ($case -eq 'trailing') { $test.WriteByte(0) }
                $test.Position = 0
                $accepted = $true
                try { Assert-InchikiForward $test } catch { $accepted = $false }
                if ($accepted -ne ($case -eq 'valid')) { throw "RDP forward test failed $case" }
                $request = [BitConverter]::ToString($test.ToArray(),0,19)
                if ($request -cne '03-00-00-13-0E-E0-00-00-00-00-00-01-00-08-00-00-00-00-00') {
                    throw 'Unexpected tunnel probe'
                }
            } finally { $test.Dispose() }
        }
        Write-Host 'Windows SSH tunnel check accepted TLS-required refusal only'
        [xml]$fake = '<Event><EventData><Data Name="Error Code">0x80004005</Data><Data Name="Server">123</Data><Data Name="Event">name</Data><Data Name="PreviousState">-1</Data><Data Name="Reason">7</Data><Data Name="NewState">12345678901</Data></EventData></Event>'
        if ((@(Get-InchikiFields 226 $fake) -join ',') -cne 'event=226 ErrorCode=0x80004005,event=226 PreviousState=-1' -or
            (@(Get-InchikiFields 1026 $fake) -join ',') -cne 'event=1026 Reason=7' -or
            @(Get-InchikiFields 42 $fake).Count -ne 0) { throw 'Client event filtering failed' }
        Write-Host 'Windows client event filter passed'
    }
    function Assert-RejectedLaunch([string]$peer, [string]$endpoint) {
        try { & $launcher -CheckOnly -Login $peer -Socket $endpoint }
        catch { return }
        throw 'Expected invalid connection arguments to be rejected'
    }
    Assert-RejectedLaunch '-oBad@host' $example
    Assert-RejectedLaunch 'name@host user' $example
    Assert-RejectedLaunch 'name@host' '/dir/../build/rdp.1234AbCd/rdp'
    Assert-RejectedLaunch 'name@host' ($example + ':22')
    Assert-RejectedLaunch 'name@host' ('/' + ('x' * 100) + $example)
    [IO.File]::AppendAllText($file, 'x')
    Assert-RejectedLaunch 'name@host' $example
    [IO.File]::WriteAllText($file, $text, [Text.Encoding]::ASCII)
    Write-Host 'Windows launcher path, argument and setting rejection tests passed'
    # Ask the installed client to parse a synthetic, loopback-only example
    # with no config and exit (-G). No listener, authentication or DNS.
    $ssh = Join-Path ([Environment]::SystemDirectory) 'OpenSSH\ssh.exe'
    if (Test-Path -LiteralPath $ssh -PathType Leaf) {
        $sshVersion = (Get-Item -LiteralPath $ssh).VersionInfo.FileVersion
        foreach ($number in 0,1) {
            & {
                $remote = @(22,2222)[$number]
                $local = 13389 + $number
                . $launcher -CheckOnly -Login 'operator@127.0.0.1' -Socket $example -SshPort $remote -LocalPort $local
                $opts = @(Get-InchikiForwardArgs)
                $config = @(& $ssh -G @opts 2>$null)
                $parsed = ($LASTEXITCODE -eq 0 -and $config -contains "port $remote" -and
                    $config -contains ('localforward [127.0.0.1]:' + $local + ' ' + $example) -and
                    $config -contains 'exitonforwardfailure yes' -and $config -contains 'forwardagent no' -and
                    $config -contains 'batchmode yes' -and ($config -match '^stricthostkeychecking (true|yes)$').Count -eq 1)
                Write-Host "Windows SSH version=$sshVersion parsed-local-socket-forward=$parsed network=untested port-case=$number"
            }
        }
    } else {
        Write-Host 'Windows SSH absent, forwarding syntax unverified'
    }
    $node = Join-Path $work 'node.exe'
    $license = Join-Path $work 'LICENSE'
    switch ($native) {
        'X64' {
            $arch = 'x64'
            $machine = 0x8664
            $approved = 'ba4e6d110e8c1592a1ecd390f6b05f3da124b13871a5be62b341a07a853c6c32'
        }
        'Arm64' {
            $arch = 'arm64'
            $machine = 0xaa64
            $approved = 'dff59da18b6ffe1bf1ca99e1d2af4906080c481740619f5b5098c0fca28bd9b7'
        }
        default { throw 'No approved comparison interpreter for this architecture' }
    }
    $options = @{ TimeoutSec = 100; MaximumRetryCount = 2; RetryIntervalSec = 2; UseBasicParsing = $true }
    Invoke-WebRequest @options -Uri 'https://raw.githubusercontent.com/nodejs/node/v24.21.0/LICENSE' -OutFile $license
    if ((Get-FileHash -LiteralPath $license -Algorithm SHA256).Hash -ne
        '5888dbb9a1d2b18f2c3e6c5f6af1b39de658372b402a0577b002777f14c62ace') {
        throw 'Node notice mismatch'
    }
    Invoke-WebRequest @options -Uri "https://nodejs.org/dist/v24.21.0/win-$arch/node.exe" -OutFile $node
    if ((Get-FileHash -LiteralPath $node -Algorithm SHA256).Hash -ne $approved) {
        throw 'Node image mismatch'
    }
    $reader = [IO.BinaryReader]::new([IO.File]::OpenRead($node))
    try {
        $reader.BaseStream.Position = 60
        $reader.BaseStream.Position = $reader.ReadUInt32()
        if ($reader.ReadUInt32() -ne 0x4550 -or $reader.ReadUInt16() -ne $machine) {
            throw 'Unexpected PE machine for local test interpreter'
        }
    } finally { $reader.Dispose() }
    if ($env:NODE_OPTIONS -or $env:NODE_PATH) { throw 'Unexpected Node environment' }
    # A separate consent window can leave MainWindowHandle unchanged.
    # Query only this verified mstsc PID on the disposable comparison host.
    # No response to a security warning can be issued by this observer.
    $uiReady = $false
    try {
        Add-Type -AssemblyName UIAutomationClient -ErrorAction Stop
        Add-Type -AssemblyName UIAutomationTypes -ErrorAction Stop
        $uiReady = $null -ne [System.Windows.Automation.AutomationElement]::ProcessIdProperty
    } catch {}
    Write-Host "mstsc window properties available=$uiReady"
    # Only count exact, fixed English labels on buttons under a verified
    # top-level window of the test process. Never request title strings,
    # text, control values, passwords or images. Never invoke an action.
    function Read-InchikiButtons($Windows, [int]$ProcessId, $Filter) {
        if ($Windows.Count -eq 0) { return 'buttons=0' }
        try {
            $element = [System.Windows.Automation.AutomationElement]
            $match = [System.Windows.Automation.PropertyCondition]
            $kind = $match::new($element::ControlTypeProperty,[System.Windows.Automation.ControlType]::Button)
            $scope = [System.Windows.Automation.TreeScope]::Descendants
            $ignoreCase = [System.Windows.Automation.PropertyConditionFlags]::IgnoreCase
            $button = [System.Windows.Automation.AndCondition]::new(
                [System.Windows.Automation.Condition[]]@($Filter,$kind))
            $choices = [ordered]@{
                certificate='View certificate'
                yes='Yes'
                no='No'
                ok='OK'
                cancel='Cancel'
                allow='Allow'
                connect='Connect'
                continueButton='Continue'
                details='Show details'
                open='Open'
            }
            $matched = [ordered]@{}
            $count = 0
            foreach ($window in $Windows) {
                if ($window.GetCurrentPropertyValue($element::ProcessIdProperty,$true) -ne $ProcessId) {
                    return 'buttons=unavailable'
                }
                $count += $window.FindAll($scope,$button).Count
                if ($count -gt 64) { return 'buttons=limit' }
                if (!$count) { continue }
                foreach ($key in $choices.Keys) {
                    if ($matched.Contains($key)) { continue }
                    $predicate = $match::new($element::NameProperty,$choices[$key],$ignoreCase)
                    $condition = [System.Windows.Automation.AndCondition]::new(
                        [System.Windows.Automation.Condition[]]@($button,$predicate))
                    if ($null -ne $window.FindFirst($scope,$condition)) { $matched[$key] = 1 }
                }
            }
            $summary = if ($matched.Count) { $matched.Keys -join ',' } else { 'none' }
            return "buttons=$count fixed=$summary"
        } catch { return 'buttons=unavailable' }
    }
    function Read-InchikiWindowCounts([int]$ProcessId) {
        if (!$uiReady) { return 'unavailable' }
        try {
            $element = [System.Windows.Automation.AutomationElement]
            $pattern = [System.Windows.Automation.WindowPattern]
            $blockedByModal = [System.Windows.Automation.WindowInteractionState]::BlockedByModalWindow
            $filter = [System.Windows.Automation.PropertyCondition]::new($element::ProcessIdProperty,$ProcessId)
            $depth = [System.Windows.Automation.TreeScope]::Children
            $items = $element::RootElement.FindAll($depth,$filter)
            if ($items.Count -gt 16) { return 'limit' }
            $shown = $offscreen = $modal = $blocked = $disabled = 0
            foreach ($item in $items) {
                if ($item.GetCurrentPropertyValue($element::ProcessIdProperty,$true) -ne $ProcessId) {
                    return 'unavailable'
                }
                $outside = $item.GetCurrentPropertyValue($element::IsOffscreenProperty,$true)
                if ($outside -is [bool]) {
                    if ($outside) { $offscreen++ } else { $shown++ }
                }
                if ([object]::Equals($item.GetCurrentPropertyValue($element::IsEnabledProperty,$true),$false)) {
                    $disabled++
                }
                if ([object]::Equals($item.GetCurrentPropertyValue($pattern::IsModalProperty,$true),$true)) {
                    $modal++
                }
                if ([object]::Equals($item.GetCurrentPropertyValue($pattern::WindowInteractionStateProperty,$true),
                    $blockedByModal)) { $blocked++ }
            }
            $buttons = Read-InchikiButtons $items $ProcessId $filter
            return "top=$($items.Count) shown=$shown outside=$offscreen modal=$modal blocked=$blocked disabled=$disabled $buttons"
        } catch { return 'unavailable' }
    }
    function Show-InchikiTlsEvents([int]$ClientPid, [datetime]$Since, [string]$Label) {
        if ($ClientPid -le 0) { return }
        foreach ($source in 'Schannel','CAPI2') {
            if ($source -eq 'Schannel') {
                $channel = 'System'
                $provider = 'Schannel'
            } else {
                $channel = 'Microsoft-Windows-CAPI2/Operational'
                $provider = 'Microsoft-Windows-CAPI2'
            }
            $summary = 'none'
            $events = @()
            try {
                if (!(Get-WinEvent -ListLog $channel -ErrorAction Stop).IsEnabled) {
                    $summary = 'disabled'
                } else {
                    $filter = "*[System[Provider[@Name='$provider'] and Execution[@ProcessID=$ClientPid]]]"
                    $events = @(Get-WinEvent -LogName $channel -FilterXPath $filter -MaxEvents 32 -ErrorAction Stop)
                    $ids = @(foreach ($record in $events) {
                        if ($record.TimeCreated -ge $Since -and $record.ProcessId -eq $ClientPid -and
                            $record.ProviderName -eq $provider) { [int]$record.Id }
                    })
                    if ($ids.Count) { $summary = $ids -join ',' }
                }
            } catch {
                if ($_.FullyQualifiedErrorId -notlike 'NoMatchingEventsFound*') { $summary = 'unavailable' }
            } finally {
                foreach ($record in $events) { $record.Dispose() }
            }
            Write-Host "mstsc $Label $source event_ids=$summary"
        }
    }
    function Read-InchikiWindow([int]$ProcessId) {
        $instance = $null
        try {
            $instance = [Diagnostics.Process]::GetProcessById($ProcessId)
            $instance.Refresh()
            if ($instance.HasExited) { return 'exited' }
            if ($instance.MainModule.FileName -ne $client -or $instance.StartTime -lt $start) {
                return 'unavailable'
            }
            $main = if ($instance.MainWindowHandle -eq [IntPtr]::Zero) { 'no-main' } else { 'main' }
            $counts = Read-InchikiWindowCounts $ProcessId
            return "$main $counts"
        } catch { return 'unavailable' }
        finally { if ($instance) { $instance.Dispose() } }
    }
    # Inspect only the PID provided by this observer, while it is running.
    # Record the first time each phase/window combination was seen. A
    # nonzero handle tells us nothing about the contents of a dialog.
    $samplePattern = '\Amstsc sample mode=(public|file|public768|file768|ipcn) max=(TLSv1\.[23]) process=([1-9][0-9]{0,8}) phase=(none|tcp|x224|tls|gcc|closed) ms=([0-9]{1,6})\z'
    if ('mstsc sample mode=file max=TLSv1.3 process=42 phase=none ms=111' -cnotmatch $samplePattern -or
        $Matches[3] -cne '42' -or $Matches[5] -cne '111' -or
        'mstsc sample mode=file max=TLSv1.3 process=42 phase=tls ms=12 extra' -cmatch $samplePattern) {
        throw 'Unexpected sample format'
    }
    $seen = @{}
    $start = Get-Date
    $lines = @(& $node --no-global-search-paths --no-addons --disable-proto=throw --disallow-code-generation-from-strings tests/rdp/observer.cjs --windows $client (Join-Path $PSHOME 'pwsh.exe') $powershell |
        ForEach-Object {
            if ($_ -cmatch $samplePattern) {
                $stage = "mode=$($Matches[1]) max=$($Matches[2]) phase=$($Matches[4])"
                $when = [int]$Matches[5]
                $state = Read-InchikiWindow ([int]$Matches[3])
                $key = "$stage window=$state"
                if (!$seen.ContainsKey($key)) {
                    $seen[$key] = $true
                    Write-Host "mstsc sample $key elapsed_ms=$when"
                }
            } else { $_ }
        })
    foreach ($line in $lines) { Write-Host $line }
    if ($LASTEXITCODE) { throw 'Local RDP observer failed' }
    # Use the same restricted diagnostic as the optional -TraceClient.
    & {
        . $launcher -CheckOnly -Login 'operator@127.0.0.1' -Socket $example
        foreach ($line in $lines) {
            if ($line -notmatch '^mstsc comparison mode=(\w+) max=([\w.]+) process=(\d+)$') { continue }
            $label = "$($Matches[1])/$($Matches[2])"
            $processId = [int]$Matches[3]
            Show-InchikiEvents $processId $start $label
            Show-InchikiTlsEvents $processId $start $label
        }
    }
    # This does not accept mstsc prompts. Test a separate, pinned Schannel
    # connection through both PowerShell engines using a one-shot endpoint.
    $engines = @((Join-Path $PSHOME 'pwsh.exe'))
    if (Test-Path -LiteralPath $powershell -PathType Leaf) { $engines += $powershell }
    foreach ($engine in $engines) {
        & $node --no-global-search-paths --no-addons --disable-proto=throw --disallow-code-generation-from-strings tests/rdp/proof.cjs --windows $launcher $engine
        if ($LASTEXITCODE) { throw 'TLS preflight comparison failed' }
    }
} finally {
    if ($work) { Remove-Item -LiteralPath $work -Recurse -Force }
    Exit-InchikiWorkspace $prior
}

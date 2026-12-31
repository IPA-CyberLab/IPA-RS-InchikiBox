# Exercise both the administrator command and its parser without networking.
# The caller supplies an isolated copy of the Windows kit.
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$Directory, [switch]$TestPipe)
$ErrorActionPreference = 'Stop'
$helper = Join-Path $Directory 'Start-InchikiBox.ps1'
$trialRoot = '/home/admin/kit'
$baseArgs = @{Login='operator@127.0.0.1'; Kit=$trialRoot; CheckOnly=$true}
$trialPin = 'TLS SHA-256 ' + ('5A:' * 31) + '5A'
$trialSocket = "$trialRoot/build/rdp.ab01cDEF/rdp"
$trialCode = 'CODE ' + ('b' * 32)
# A redirected console peer exercises the same byte stream and input EOF
# as SSH. Send only fixed synthetic records, never a network address.
if ($TestPipe) {
    $outgoing = [Console]::OpenStandardOutput()
    # One test-only byte separates this host's process startup from
    # delivery of the unchanged four records. Never sent over SSH.
    $outgoing.WriteByte(6)
    $outgoing.Flush()
    foreach ($part in 'RESUME tools/rdp-start resume build/diary.AbCd1234', $trialPin,
        "RDP $trialSocket", $trialCode) {
        $bytes = [Text.Encoding]::ASCII.GetBytes($part + [char]10)
        $outgoing.Write($bytes,0,$bytes.Length)
        $outgoing.Flush()
        Start-Sleep -Milliseconds 30
    }
    if ([Console]::In.Read() -ne -1) { throw 'Expected input shutdown' }
    return
}
function Wait-TrialPeer([IO.Stream]$Stream) {
    $ready = [byte[]]::new(1)
    $read = $Stream.ReadAsync($ready, 0, 1)
    if (!$read.Wait(60000)) { throw 'Offline PowerShell peer startup timed out' }
    if ($read.Result -ne 1 -or $ready[0] -ne 6) { throw 'Offline PowerShell peer not ready' }
}
foreach ($marker in -1, 5, 6) {
    $mock = [IO.MemoryStream]::new()
    if ($marker -ge 0) {
        $mock.WriteByte($marker)
        $mock.Position = 0
    }
    $accepted = $false
    try {
        Wait-TrialPeer $mock
        $accepted = $true
    } catch {
        if ($_.Exception.Message -cne 'Offline PowerShell peer not ready') { throw }
    } finally { $mock.Dispose() }
    if ($accepted -ne ($marker -eq 6)) {
        throw 'Offline readiness check'
    }
}
function Get-TrialLines([string]$Name) {
    return @("RESUME tools/rdp-start resume $Name",$trialPin,"RDP $trialSocket",$trialCode,'') -join ([char]10)
}
function Read-TrialLines([string]$Text) {
    $raw = [Text.Encoding]::ASCII.GetBytes($Text)
    $pipe = [IO.MemoryStream]::new($raw,$false)
    try { return Read-InchikiStart $pipe 1500 }
    finally { $pipe.Dispose() }
}
function Assert-TrialRejected([string]$Text) {
    try { $null = Read-TrialLines $Text }
    catch {
        if ($_.Exception.Message.Contains($trialCode)) { throw 'Sensitive output' }
        return
    }
    throw 'Accepted a malformed response'
}
function Test-TrialStart {
    param([string]$App)
    . $helper @baseArgs -Desktop $App | Out-Null
    $line = @(Get-InchikiStartArgs) -join ' '
    $expected = '-4 -T -F none -p 22 -o BatchMode=yes -o ForwardAgent=no -o ClearAllForwardings=yes ' +
        '-o StrictHostKeyChecking=yes -o UpdateHostKeys=no -o ConnectTimeout=15 ' +
        "operator@127.0.0.1 cd $trialRoot && exec tools/rdp-start new $App"
    if ($line -cne $expected) { throw 'Wrong start arguments' }
    if ($forward.Tall -ne ($App -ceq 'desk720')) { throw 'Wrong display choice' }
    $name = "build/$App.AbCd1234"
    $received = Read-TrialLines (Get-TrialLines $name)
    if ($received.Session -cne $name -or $received.Fingerprint -cne $trialPin -or
        $received.Socket -cne $trialSocket -or $received.Code -cne $trialCode) {
        throw 'Unexpected session data'
    }
}
$openerPath = Join-Path $Directory 'Open-InchikiBox.ps1'
$openArgs = @{Login='operator@127.0.0.1'; Socket=$trialSocket; CheckOnly=$true}
$valid = $trialPin.Substring('TLS SHA-256 '.Length)
& $openerPath @openArgs -TlsSha256 $valid | Out-Null
$noPin = $false
try { & $openerPath @openArgs -ManagedTls | Out-Null } catch { $noPin = $true }
if (!$noPin) { throw 'Managed TLS accepted a missing fingerprint' }
& {
    . $openerPath @openArgs -ManagedTls -TlsSha256 $valid | Out-Null
    $strict = New-InchikiSessionFile
    if ($strict -eq $connection) { throw 'Expected an independent managed file' }
    try {
        $expected = [IO.File]::ReadAllText($connection).Replace('authentication level:i:2','authentication level:i:1')
        if ([IO.File]::ReadAllText($strict) -cne $expected) { throw 'Managed file mismatch' }
    } finally { [IO.File]::Delete($strict) }
}
& {
    . $helper @baseArgs -ManagedTls -Desktop desk720 | Out-Null
    if (!$forward.ManagedTls -or !$forward.Tall -or
        !(@(Get-InchikiStartArgs) -join ' ').EndsWith('exec tools/rdp-start managed new desk720')) {
        throw 'Managed launch selection'
    }
    $plain = Get-TrialLines 'build/desk720.AbCd1234'
    Assert-TrialRejected $plain
    $reply = $plain.Replace('rdp-start resume','rdp-start managed resume')
    if ((Read-TrialLines $reply).Session -cne 'build/desk720.AbCd1234') { throw 'Managed reply' }
    . $helper @baseArgs -ManagedTls -Resume 'build/desk720.AbCd1234' | Out-Null
    if (!(@(Get-InchikiStartArgs) -join ' ').EndsWith('exec tools/rdp-start managed resume build/desk720.AbCd1234')) {
        throw 'Managed resume selection'
    }
    if ((Read-TrialLines $reply).Session -cne 'build/desk720.AbCd1234') { throw 'Managed resume' }
    . $helper @baseArgs -Desktop desk720 | Out-Null
    Assert-TrialRejected $reply
}
foreach ($invalid in @('', $valid.ToLowerInvariant(), $valid.Substring(1), $trialPin, ($valid + [char]10))) {
    $refused = $false
    try { & $openerPath @openArgs -TlsSha256 $invalid | Out-Null } catch { $refused = $true }
    if (!$refused) { throw 'Invalid preflight fingerprint accepted' }
}
foreach ($entry in 'notes','desk','desk720','diary','calendar','sticky','tray','stamp','courier','journal','worklog','iconarea','paper','notebook','panel','panelarm','meter','meterarm','inventory','inventoryarm') {
    Test-TrialStart $entry
}
& {
    . $helper @baseArgs -CheckTls -Resume 'build/desk720.AbCd1234' | Out-Null
    if (!$forward.Tall) { throw 'Wrong display on reopen' }
    $tallReply = Read-TrialLines (Get-TrialLines 'build/desk720.AbCd1234')
    if ($tallReply.Session -cne 'build/desk720.AbCd1234') { throw 'Tall session response' }
    Assert-TrialRejected (Get-TrialLines 'build/desk.AbCd1234')
}
& {
    . $helper @baseArgs -Resume 'build/diary.AbCd1234' -SshPort 2222 -LocalPort 13390 | Out-Null
    $line = @(Get-InchikiStartArgs) -join ' '
    if (!$line.StartsWith('-4 -T -F none -p 2222 ') -or
        !$line.EndsWith("cd $trialRoot && exec tools/rdp-start resume build/diary.AbCd1234") -or
        $forward.LocalPort -ne 13390) {
        throw 'Wrong resume arguments'
    }
    $child = [Diagnostics.Process]::new()
    $child.StartInfo.FileName = [Diagnostics.Process]::GetCurrentProcess().MainModule.FileName
    $child.StartInfo.Arguments = '-NoLogo -NoProfile -NonInteractive -File "' + $PSCommandPath + '" -Directory "' +
        $Directory + '" -TestPipe'
    $child.StartInfo.UseShellExecute = $false
    $child.StartInfo.RedirectStandardInput = $true
    $child.StartInfo.RedirectStandardOutput = $true
    $running = $false
    try {
        $elapsed = [Diagnostics.Stopwatch]::StartNew()
        $running = $child.Start()
        if (!$running) { throw 'Offline stream peer could not start' }
        Wait-TrialPeer $child.StandardOutput.BaseStream
        $startup = $elapsed.ElapsedMilliseconds
        $elapsed.Restart()
        $data = Read-InchikiStart $child.StandardOutput.BaseStream 20000
        Write-Host "Offline PowerShell peer startup_ms=$startup handshake_ms=$($elapsed.ElapsedMilliseconds)"
        if ($data.Session -cne 'build/diary.AbCd1234' -or $data.Code -cne $trialCode -or $child.HasExited) {
            throw 'Offline stream handshake'
        }
        $child.StandardInput.Close()
        if (!$child.WaitForExit(10000) -or $child.ExitCode) { throw 'Offline stream shutdown' }
    } finally {
        if ($running -and !$child.HasExited) { $child.Kill() }
        $child.Dispose()
    }
    $good = Get-TrialLines 'build/diary.AbCd1234'
    if ((Read-TrialLines $good).Code -cne $trialCode) { throw 'Resume response' }
    Assert-TrialRejected $good.Replace('AbCd1234','AbCd1235')
    Assert-TrialRejected $good.Replace('diary','notes')
    Assert-TrialRejected $good.Replace('tools/rdp-start','tools/rdp-notes')
    Assert-TrialRejected $good.Replace('5A:','AB')
    Assert-TrialRejected $good.Replace('rdp.ab01cDEF','rdp.abcdefgh/..')
    Assert-TrialRejected $good.Replace($trialRoot,"$trialRoot-extra")
    Assert-TrialRejected $good.Replace('/rdp.ab','/link.ab')
    Assert-TrialRejected $good.Replace('CODE b','CODE z')
    Assert-TrialRejected $good.TrimEnd()
    Assert-TrialRejected ($good + 'extra')
    Assert-TrialRejected ([string][char]0 + $good)
    Assert-TrialRejected ('x' * 513)
}
foreach ($wrong in @(@{Kit='kit'},@{Kit="/a`n/b"},@{Kit='/a;exit'},@{Kit='/a/../b'},@{Kit='/a/./b'},
    @{Kit='/b//c'},@{Kit='/a $(date)'},@{Kit='/x/*'},@{Kit=('/' + ('a' * 85))},
    @{Desktop='desk721'},@{Resume='build/desk721.AbCd1234'},@{Desktop='desk720 extra'},
    @{Desktop='Tray'},@{Desktop='new diary'},@{Desktop='notes;echo'},@{Desktop='../notes'},
    @{Resume='build/diary.abcdefgh/'},@{Resume='build/diary.XXXXXX'},@{Resume='/build/tray.12345678'},
    @{Desktop='notes'; Resume='build/notes.12345678'},@{Login='-v'},@{Login='operator@test|calc'})) {
    $opts = $baseArgs.Clone()
    foreach ($key in $wrong.Keys) { $opts[$key] = $wrong[$key] }
    $refused = $false
    try { $null = & $helper @opts } catch { $refused = $true }
    if (!$refused) { throw 'Invalid admin command accepted' }
}
# The same check must fail in both shells, even without a hash cmdlet.
$trusted = [IO.File]::ReadAllBytes($openerPath)
try {
    [IO.File]::AppendAllText($openerPath, '# modified')
    $refused = $false
    try { $null = & $helper @baseArgs } catch { $refused = $_.Exception.Message -ceq 'Unexpected local launcher.' }
    if (!$refused) { throw 'Expected a launcher hash failure' }
} finally { [IO.File]::WriteAllBytes($openerPath, $trusted) }
Write-Host "Windows RDP operator launch and restart checked offline using $($PSVersionTable.PSVersion)"

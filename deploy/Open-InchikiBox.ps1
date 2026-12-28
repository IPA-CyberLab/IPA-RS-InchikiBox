# Optional Windows launcher. Leave the mstsc security prompts to the operator.
# No credentials, session code, elevation or trust-store access are needed.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Login,
    [Parameter(Mandatory = $true)][string]$Socket,
    [switch]$CheckOnly,
    [switch]$TraceClient
)
Set-StrictMode -Version 3.0
$ErrorActionPreference = 'Stop'

# Windows PowerShell 5.1 joins native arguments with spaces. Keep both user
# values to an unquoted ASCII subset and never construct shell commands.
if ($Login -cnotmatch '\A[A-Za-z0-9_][A-Za-z0-9_.-]{0,63}@[A-Za-z0-9][A-Za-z0-9.-]{0,252}\z') {
    throw 'Expected user@host (DNS name or IPv4).'
}
if ($Socket.Length -gt 107 -or
    $Socket -cnotmatch '\A/(?:[A-Za-z0-9_.-]+/)*build/(?:rdp|link)\.[a-zA-Z0-9]{8}/rdp\z' -or
    $Socket -match '/\.{1,2}/') {
    throw 'Use the full Linux path printed after RDP.'
}
$connection = Join-Path $PSScriptRoot 'InchikiBox.rdp'
function Assert-InchikiClientFile {
    $file = Get-Item -LiteralPath $connection -Force
    if ($file.PSIsContainer -or ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        (Get-FileHash -LiteralPath $connection -Algorithm SHA256).Hash -ne
        'e8ef2b243ac383d7e348cf4f9dc42cf91de76cc4dd098d217d429890eca22a60') {
        throw 'Unexpected RDP client settings.'
    }
}
# A local SSH listener can exist even if the remote SSH daemon denies
# direct-streamlocal. Require the exact TLS-required refusal and EOF before
# launching mstsc. This probe sends no cookie, name, password or session code.
function Assert-InchikiForward([IO.Stream]$Wire) {
    [byte[]]$packet = 3,0,0,19,14,224,0,0,0,0,0,1,0,8,0,0,0,0,0
    $Wire.Write($packet,0,$packet.Length)
    $Wire.Flush()
    $used = 0
    while ($used -lt $packet.Length) {
        $n = $Wire.Read($packet,$used,($packet.Length - $used))
        if (!$n) { throw 'Incomplete RDP refusal.' }
        $used += $n
    }
    $value = [BitConverter]::ToString($packet)
    if ($value -cne '03-00-00-13-0E-D0-00-00-00-00-00-03-00-08-00-01-00-00-00' -or
        $Wire.ReadByte() -ne -1) {
        throw 'TLS-required RDP endpoint expected.'
    }
}
# Restrict optional diagnostics to our own mstsc process. Never write
# XML, event messages, server or account names, certificates or addresses.
function Get-InchikiFields([int]$Number,[xml]$Entry) {
    if ($Number -eq 1026) { $allowed = @('Reason') }
    elseif ($Number -eq 226) { $allowed = @('PreviousState','NewState','Event','Error Code') }
    else { return }
    foreach ($part in $Entry.SelectNodes("//*[local-name()='Data']")) {
        $field = $part.GetAttribute('Name')
        if ($field -cin $allowed -and $part.InnerText -cmatch '\A(?:-?[0-9]{1,10}|0[xX][0-9a-fA-F]{1,8})\z') {
            $key = $field.Replace(' ','')
            Write-Output "event=$Number $key=$($part.InnerText)"
        }
    }
}
function Show-InchikiEvents([int]$ClientPid,[datetime]$Since,[string]$Label) {
    if ($ClientPid -le 0) { return }
    $channel = 'Microsoft-Windows-TerminalServices-RDPClient/Operational'
    $filter = "*[System[Execution[@ProcessID=$ClientPid]]]"
    $ids = @()
    try {
        $events = @(Get-WinEvent -LogName $channel -FilterXPath $filter -MaxEvents 64 -ErrorAction Stop)
        foreach ($record in $events) {
            if ($record.TimeCreated -lt $Since -or $record.ProcessId -ne $ClientPid) { continue }
            $number = [int]$record.Id
            $ids += $number
            if ($number -eq 1026 -or $number -eq 226) {
                $entry = [xml]$record.ToXml()
                foreach ($detail in (Get-InchikiFields $number $entry)) {
                    Write-Host "mstsc $Label $detail"
                }
            }
        }
    } catch { Write-Host "mstsc $Label client event data unavailable" }
    if ($ids.Count) { Write-Host "mstsc $Label client event IDs $($ids -join ',')" }
}
Assert-InchikiClientFile
if ($CheckOnly) {
    Write-Output 'Checked local RDP file and forwarding arguments. No network access.'
    return
}

$system = [Environment]::SystemDirectory
$ssh = Join-Path $system 'OpenSSH\ssh.exe'
$mstsc = Join-Path $system 'mstsc.exe'
if (!(Test-Path -LiteralPath $ssh -PathType Leaf) -or !(Test-Path -LiteralPath $mstsc -PathType Leaf)) {
    throw 'The Windows OpenSSH client and Remote Desktop Connection are required.'
}
$endpoint = '127.0.0.1:13389:' + $Socket
$sshArgs = @('-4','-N','-T','-F','none','-o','BatchMode=yes','-o','ForwardAgent=no',
    '-o','StrictHostKeyChecking=yes','-o','UpdateHostKeys=no','-o','ExitOnForwardFailure=yes',
    '-o','ConnectTimeout=15','-L',$endpoint,$Login)
$tunnel = $null
try {
    $tunnel = Start-Process -FilePath $ssh -ArgumentList $sshArgs -PassThru -NoNewWindow
    $watch = [Diagnostics.Stopwatch]::StartNew()
    $ready = $false
    while ($watch.Elapsed.TotalSeconds -lt 25) {
        if ($tunnel.HasExited) { throw 'SSH failed. Check your known host, key, account and local port.' }
        $listeners = @(NetTCPIP\Get-NetTCPConnection -State Listen -LocalPort 13389 -ErrorAction SilentlyContinue)
        if ($listeners.Count -gt 0) {
            if ($listeners.Count -ne 1 -or $listeners[0].LocalAddress -ne '127.0.0.1' -or
                $listeners[0].OwningProcess -ne $tunnel.Id) {
                throw 'Port 13389 is not owned exclusively by this SSH connection.'
            }
            $ready = $true
            break
        }
        Start-Sleep -Milliseconds 200
    }
    if (!$ready) { throw 'SSH did not open the loopback port.' }
    $probe = [Net.Sockets.TcpClient]::new([Net.Sockets.AddressFamily]::InterNetwork)
    try {
        $probe.SendTimeout = $probe.ReceiveTimeout = 5000
        $connect = $probe.ConnectAsync([Net.IPAddress]::Loopback,13389)
        if (!$connect.Wait(5000)) { throw 'Forward connection timed out.' }
        Assert-InchikiForward ($probe.GetStream())
    } catch {
        throw 'SSH is listening but the RDP check failed. Check the Linux socket, active viewer and SSH forwarding permission.'
    } finally {
        $probe.Dispose()
    }
    Assert-InchikiClientFile
    if ($tunnel.HasExited) { throw 'SSH connection ended.' }
    Write-Host 'Check the TLS SHA-256 on the Linux console. Do not type Windows credentials.'
    $begin = Get-Date
    $viewer = Start-Process -FilePath $mstsc -PassThru -ArgumentList @(('"' + $connection + '"'), '/public')
    try {
        [void](Read-Host 'Keep this window open. After closing Remote Desktop, press Enter to end SSH')
        if ($TraceClient) { Show-InchikiEvents $viewer.Id $begin 'local' }
    } finally {
        $viewer.Dispose()
    }
} finally {
    if ($null -ne $tunnel) {
        if (!$tunnel.HasExited) { $tunnel.Kill(); [void]$tunnel.WaitForExit(5000) }
        $tunnel.Dispose()
    }
}

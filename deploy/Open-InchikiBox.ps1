# Optional Windows launcher. Leave the mstsc security prompts to the operator.
# No credentials, session code, elevation or trust-store access are needed.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Login,
    [Parameter(Mandatory = $true)][string]$Socket,
    [ValidateRange(1,65535)][int]$SshPort = 22,
    [ValidateRange(1024,65535)][int]$LocalPort = 13389,
    [switch]$Tall,
    [string]$TlsSha256,
    [switch]$ManagedTls,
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
$pinChosen = $PSBoundParameters.ContainsKey('TlsSha256')
if ($ManagedTls -and !$pinChosen) { throw 'Managed TLS requires the SSH fingerprint.' }
if ($pinChosen -and $TlsSha256 -cnotmatch '\A(?:[A-F0-9]{2}:){31}[A-F0-9]{2}\z') {
    throw 'Use the full uppercase fingerprint printed after TLS SHA-256.'
}
if ($Tall) {
    $connection = Join-Path $PSScriptRoot 'InchikiBox-768.rdp'
    $expectedSettings = '45e552c219851b3c3eac415183af0c711c862d05dcde63f2a4b0cb46fcaad61c'
} else {
    $connection = Join-Path $PSScriptRoot 'InchikiBox.rdp'
    $expectedSettings = 'e8ef2b243ac383d7e348cf4f9dc42cf91de76cc4dd098d217d429890eca22a60'
}
function Get-InchikiSettings {
    $file = Get-Item -LiteralPath $connection -Force
    if ($file.PSIsContainer -or ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
        $file.Length -gt 4096) { throw 'Expected a small regular RDP file.' }
    # Hash and derive from the same bytes even if the path is replaced.
    $bytes = [IO.File]::ReadAllBytes($connection)
    # A child Windows PowerShell may not have the file-hash module on PSModulePath.
    $sha = [Security.Cryptography.SHA256]::Create()
    try { $hash = [BitConverter]::ToString($sha.ComputeHash($bytes)).Replace('-','') }
    finally { $sha.Dispose() }
    if ($hash -ne $expectedSettings) { throw 'Unexpected RDP client settings.' }
    $text = [Text.Encoding]::ASCII.GetString($bytes)
    if ($ManagedTls) {
        $text = $text.Replace('authentication level:i:2','authentication level:i:1')
        if (!$text.Contains("`r`nauthentication level:i:1`r`n")) {
            throw 'Missing mandatory server authentication.'
        }
    }
    return $text.Replace('127.0.0.1:13389', "127.0.0.1:$LocalPort")
}
function New-InchikiSessionFile {
    $settings = Get-InchikiSettings
    if (!$ManagedTls -and $LocalPort -eq 13389) { return $connection }
    # A second session gets its own address. Do not depend on conflicting
    # /v and file settings or write to a shared temporary directory.
    $suffix = [Guid]::NewGuid().ToString('N')
    $path = Join-Path ([IO.Path]::GetDirectoryName($connection)) "InchikiBox-$LocalPort-$suffix.rdp"
    $data = [Text.Encoding]::ASCII.GetBytes($settings)
    $stream = [IO.File]::Open($path,'CreateNew','Write','None')
    try {
        try { $stream.Write($data,0,$data.Length) } finally { $stream.Dispose() }
        if ([IO.File]::ReadAllText($path) -cne $settings) { throw 'Session file mismatch.' }
        return $path
    } catch {
        [IO.File]::Delete($path)
        throw
    }
}
function Get-InchikiForwardArgs {
    $endpoint = '127.0.0.1:' + $LocalPort + ':' + $Socket
    return @('-4','-N','-T','-F','none','-p',"$SshPort",'-o','BatchMode=yes','-o','ForwardAgent=no',
        '-o','StrictHostKeyChecking=yes','-o','UpdateHostKeys=no','-o','ExitOnForwardFailure=yes',
        '-o','ConnectTimeout=15','-L',$endpoint,$Login)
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
# Compare one freshly issued loopback leaf with the exact public digest from
# the authenticated SSH channel. This policy belongs only to this SslStream.
# Do not change Windows trust, mstsc settings, certificate stores or dialogs.
function Confirm-InchikiTls([int]$Port,[string]$Pin) {
    if ($Port -lt 1024 -or $Port -gt 65535 -or
        $Pin -cnotmatch '\A(?:[A-F0-9]{2}:){31}[A-F0-9]{2}\z') {
        throw 'Expected a loopback port and a complete TLS SHA-256 fingerprint.'
    }
    $peer = [Net.Sockets.TcpClient]::new([Net.Sockets.AddressFamily]::InterNetwork)
    $tls = $null
    $proof = @{ Pin=$Pin; Status='not checked'; Managed=[bool]$ManagedTls }
    try {
        $peer.SendTimeout = $peer.ReceiveTimeout = 5000
        $task = $peer.ConnectAsync([Net.IPAddress]::Loopback,$Port)
        if (!$task.Wait(5000)) { throw 'TLS probe connection timed out.' }
        $wire = $peer.GetStream()
        # X.224, only PROTOCOL_SSL. No cookie or client identity.
        [byte[]]$packet = 3,0,0,19,14,224,0,0,0,0,0,1,0,8,0,1,0,0,0
        $wire.Write($packet,0,$packet.Length)
        $used = 0
        while ($used -lt $packet.Length) {
            $n = $wire.Read($packet,$used,($packet.Length - $used))
            if (!$n) { throw 'Incomplete RDP negotiation for TLS check.' }
            $used += $n
        }
        if ([BitConverter]::ToString($packet) -cne '03-00-00-13-0E-D0-00-00-00-00-00-02-00-08-00-01-00-00-00') {
            throw 'Forwarded endpoint did not select RDP over TLS.'
        }
        $policy = [Net.Security.RemoteCertificateValidationCallback]{
            param($sender,$certificate,$chain,$errors)
            $proof.Status = 'certificate'
            if ($null -eq $certificate -or $null -eq $chain) { return $false }
            $sha = [Security.Cryptography.SHA256]::Create()
            try {
                $actual = [BitConverter]::ToString($sha.ComputeHash($certificate.GetRawCertData())).Replace('-',':')
            } finally { $sha.Dispose() }
            if ($actual -cne $proof.Pin) {
                $proof.Status = 'different leaf'
                return $false
            }
            if ($proof.Managed) {
                $proof.Status = 'managed trust'
                if ($errors -ne [Net.Security.SslPolicyErrors]::None -or
                    $chain.ChainStatus.Length -ne 0 -or $chain.ChainElements.Count -lt 2 -or
                    $chain.ChainElements[0].Certificate.GetRawCertDataString() -cne $certificate.GetRawCertDataString()) {
                    return $false
                }
                $proof.Status = 'match'
                return $true
            }
            # The kit creates one self-signed server leaf. Reject name, time,
            # usage and all other errors, including a different cert chain.
            $proof.Status = 'policy'
            if ($chain.ChainElements.Count -ne 1 -or
                $chain.ChainElements[0].Certificate.GetRawCertDataString() -cne $certificate.GetRawCertDataString()) {
                return $false
            }
            if ($errors -ne [Net.Security.SslPolicyErrors]::None -and
                $errors -ne [Net.Security.SslPolicyErrors]::RemoteCertificateChainErrors) { return $false }
            foreach ($item in $chain.ChainStatus) {
                if ($item.Status -ne [Security.Cryptography.X509Certificates.X509ChainStatusFlags]::UntrustedRoot) {
                    return $false
                }
            }
            if ($errors -ne [Net.Security.SslPolicyErrors]::None -and !$chain.ChainStatus.Length) { return $false }
            $proof.Status = 'match'
            return $true
        }
        $tls = [Net.Security.SslStream]::new($wire,$false,$policy)
        try {
            if ($ManagedTls) {
                # Windows validates the operator's PKI, including revocation.
                $tls.AuthenticateAsClient('127.0.0.1',$null,[Security.Authentication.SslProtocols]::None,$true)
            } else {
                $tls.AuthenticateAsClient('127.0.0.1')
            }
        } catch {
            if ($proof.Status -ceq 'different leaf') { throw 'TLS SHA-256 mismatch.' }
            throw "TLS check failed ($($proof.Status))."
        }
        if ($proof.Status -cne 'match' -or !$tls.IsAuthenticated -or !$tls.IsEncrypted -or
            !$tls.IsSigned -or $tls.IsMutuallyAuthenticated -or
            $tls.SslProtocol.ToString() -cnotin @('Tls12','Tls13')) {
            throw 'Expected a pinned TLS 1.2 or 1.3 server connection.'
        }
        return $tls.SslProtocol.ToString()
    } finally {
        try { if ($null -ne $tls) { $tls.Dispose() } }
        finally { $peer.Dispose() }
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
[void](Get-InchikiSettings)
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
$sshArgs = @(Get-InchikiForwardArgs)
$launch = $null
$tunnel = $null
try {
    $tunnel = Start-Process -FilePath $ssh -ArgumentList $sshArgs -PassThru -NoNewWindow
    $watch = [Diagnostics.Stopwatch]::StartNew()
    $ready = $false
    while ($watch.Elapsed.TotalSeconds -lt 25) {
        if ($tunnel.HasExited) { throw 'SSH failed. Check your known host, key, account and local port.' }
        $listeners = @(NetTCPIP\Get-NetTCPConnection -State Listen -LocalPort $LocalPort -ErrorAction SilentlyContinue)
        if ($listeners.Count -gt 0) {
            if ($listeners.Count -ne 1 -or $listeners[0].LocalAddress -ne '127.0.0.1' -or
                $listeners[0].OwningProcess -ne $tunnel.Id) {
                throw "Port $LocalPort is not owned exclusively by this SSH connection."
            }
            $ready = $true
            break
        }
        Start-Sleep -Milliseconds 200
    }
    if (!$ready) { throw 'SSH did not open the loopback port.' }
    if ($pinChosen) {
        $negotiated = Confirm-InchikiTls $LocalPort $TlsSha256
        Write-Host "Forwarded TLS SHA-256 matched ($negotiated). Verify the separate mstsc connection too."
    }
    $probe = [Net.Sockets.TcpClient]::new([Net.Sockets.AddressFamily]::InterNetwork)
    try {
        $probe.SendTimeout = $probe.ReceiveTimeout = 5000
        $connect = $probe.ConnectAsync([Net.IPAddress]::Loopback,$LocalPort)
        if (!$connect.Wait(5000)) { throw 'Forward connection timed out.' }
        Assert-InchikiForward ($probe.GetStream())
    } catch {
        throw 'SSH is listening but the RDP check failed. Check the Linux socket, active viewer and SSH forwarding permission.'
    } finally {
        $probe.Dispose()
    }
    $launch = New-InchikiSessionFile
    if ($tunnel.HasExited) { throw 'SSH connection ended.' }
    Write-Host 'Check the TLS SHA-256 on the Linux console. Do not type Windows credentials.'
    Write-Host "Expect 127.0.0.1:$LocalPort in the connection settings."
    if ($Tall) { Write-Host 'Remote Desktop size: 1024 x 768.' }
    if ($launch -ne $connection) {
        Write-Host ('Reconnect file while SSH runs: ' + [IO.Path]::GetFileName($launch))
    }
    $begin = Get-Date
    $viewer = Start-Process -FilePath $mstsc -PassThru -ArgumentList @(('"' + $launch + '"'), '/public')
    try {
        [void](Read-Host 'Keep this window open. After closing Remote Desktop, press Enter to end SSH')
        if ($TraceClient) { Show-InchikiEvents $viewer.Id $begin 'local' }
    } finally {
        $viewer.Dispose()
    }
} finally {
    try {
        if ($null -ne $tunnel) {
            if (!$tunnel.HasExited) { $tunnel.Kill(); [void]$tunnel.WaitForExit(5000) }
            $tunnel.Dispose()
        }
    } finally {
        if ($launch -and $launch -ne $connection) { [IO.File]::Delete($launch) }
    }
}

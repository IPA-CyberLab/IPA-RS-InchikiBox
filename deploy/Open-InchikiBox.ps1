# Optional Windows launcher. Leave the mstsc security prompts to the operator.
# No credentials, session code, elevation or trust-store access are needed.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Login,
    [Parameter(Mandatory = $true)][string]$Socket,
    [switch]$CheckOnly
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
        'df41381ce124cf07be7acd8c1013a44041036242aac6e42fd80882c2d08cb6bb') {
        throw 'Unexpected RDP client settings.'
    }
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
    Assert-InchikiClientFile
    if ($tunnel.HasExited) { throw 'SSH connection ended.' }
    Write-Host 'Check the TLS SHA-256 on the Linux console. Do not type Windows credentials.'
    Start-Process -FilePath $mstsc -ArgumentList @(('"' + $connection + '"'), '/public')
    [void](Read-Host 'Keep this window open. After closing Remote Desktop, press Enter to end SSH')
} finally {
    if ($null -ne $tunnel) {
        if (!$tunnel.HasExited) { $tunnel.Kill(); [void]$tunnel.WaitForExit(5000) }
        $tunnel.Dispose()
    }
}

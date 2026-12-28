# Disposable Windows reference only. This transport check is independent
# of mstsc. The pin and synthetic GCC settings come from the parent pipe.
# No private key, system certificate store, login or Windows desktop.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][ValidateRange(1,65535)][int]$Port,
    [Parameter(Mandatory = $true)][ValidateSet('Tls12','Tls13')][string]$Protocol
)
Set-StrictMode -Version 3.0
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/workspace.ps1"
$prior = Enter-InchikiWorkspace
$client = $null
$encrypted = $null
$expected = $null
try {
    if ($env:GITHUB_ACTIONS -ne 'true' -or $env:GITHUB_EVENT_NAME -ne 'push' -or
        $env:RUNNER_ENVIRONMENT -ne 'github-hosted') { throw 'Hosted comparison only' }
    Write-Output "Transport comparison PowerShell=$($PSVersionTable.PSVersion) CLR=$([Environment]::Version)"
    $der = [Convert]::FromBase64String([Console]::In.ReadLine())
    $initial = [Convert]::FromBase64String([Console]::In.ReadLine())
    if ($der.Length -gt 4096 -or $initial.Length -gt 4096 -or $initial.Length -lt 8) {
        throw 'Invalid comparison data'
    }
    $expected = [Security.Cryptography.X509Certificates.X509Certificate2]::new($der)
    if ($expected.HasPrivateKey -or !$expected.MatchesHostname('127.0.0.1',$false,$false) -or
        !$expected.MatchesHostname('localhost',$false,$false)) { throw 'Loopback SAN required' }

    # A connection-specific chain policy, using only the expected self-signed
    # leaf as the trust anchor. SSL still checks date, SAN, signature and EKU.
    $policy = [Security.Cryptography.X509Certificates.X509ChainPolicy]::new()
    $policy.DisableCertificateDownloads = $true
    $policy.RevocationMode = 'Offline'
    $policy.RevocationFlag = 'ExcludeRoot'
    $policy.TrustMode = 'CustomRootTrust'
    [void]$policy.CustomTrustStore.Add($expected)
    $options = [Net.Security.SslClientAuthenticationOptions]::new()
    $options.TargetHost = '127.0.0.1'
    $options.EnabledSslProtocols = $Protocol
    $options.CertificateChainPolicy = $policy

    $client = [Net.Sockets.TcpClient]::new([Net.Sockets.AddressFamily]::InterNetwork)
    $client.SendTimeout = $client.ReceiveTimeout = 5000
    $client.Connect([Net.IPAddress]::Loopback, $Port)
    $wire = $client.GetStream()
    # TPKT + X.224 with no routing cookie, only PROTOCOL_SSL.
    [byte[]]$request = 3,0,0,19,14,224,0,0,0,0,0,1,0,8,0,1,0,0,0
    $wire.Write($request,0,$request.Length)
    $wire.ReadExactly($request,0,$request.Length)
    if ([Convert]::ToHexString($request) -cne '030000130ED000000000000200080001000000') {
        throw 'Expected TLS selection'
    }
    $encrypted = [Net.Security.SslStream]::new($wire,$false)
    $encrypted.AuthenticateAsClient($options)
    if (!$encrypted.IsAuthenticated -or !$encrypted.IsEncrypted -or !$encrypted.IsSigned -or
        $encrypted.IsMutuallyAuthenticated -or $encrypted.SslProtocol.ToString() -ne $Protocol -or
        $encrypted.RemoteCertificate.GetRawCertDataString() -cne $expected.GetRawCertDataString()) {
        throw 'TLS version or certificate mismatch'
    }
    $encrypted.Write($initial,0,$initial.Length)
    $encrypted.Flush()
    Write-Output "Schannel $Protocol loopback SAN and certificate pin matched, synthetic GCC sent"
} catch {
    $cause = $_.Exception.GetBaseException()
    Write-Output "Schannel $Protocol failed type=$($cause.GetType().Name) hresult=$($cause.HResult)"
    exit 1
} finally {
    if ($null -ne $encrypted) { $encrypted.Dispose() }
    if ($null -ne $client) { $client.Dispose() }
    if ($null -ne $expected) { $expected.Dispose() }
    Exit-InchikiWorkspace $prior
}

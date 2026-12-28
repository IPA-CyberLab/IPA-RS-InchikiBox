# Disposable comparison only. The child talks only to the one-use
# loopback server created by tests/rdp/proof.cjs. No GUI or credentials.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Opener,
    [Parameter(Mandatory = $true)][ValidateRange(1024,65535)][int]$TestPort,
    [switch]$Mismatch
)
Set-StrictMode -Version 3.0
$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true' -or $env:GITHUB_EVENT_NAME -ne 'push' -or
    $env:RUNNER_ENVIRONMENT -ne 'github-hosted') { throw 'Hosted comparison only' }
$testPin = [Console]::In.ReadLine()
if ($testPin -cnotmatch '\A(?:[A-F0-9]{2}:){31}[A-F0-9]{2}\z') { throw 'Invalid probe input' }
. $Opener -CheckOnly -Login 'tester@127.0.0.1' -Socket '/home/test/build/rdp.a1b2c3d4/rdp' -TlsSha256 $testPin | Out-Null
try {
    $result = Confirm-InchikiTls $TestPort $testPin
} catch {
    if ($Mismatch -and $_.Exception.Message -ceq 'TLS SHA-256 mismatch.') {
        Write-Host "SSH pin test PowerShell=$($PSVersionTable.PSVersion) CLR=$([Environment]::Version) rejected different leaf"
        exit 0
    }
    throw
}
if ($Mismatch -or $result -cnotin @('Tls12','Tls13')) { throw 'Unexpected TLS result' }
Write-Host "SSH pin test PowerShell=$($PSVersionTable.PSVersion) CLR=$([Environment]::Version) matched $result"

# Test the ephemeral public leaves seen by this comparison. Both chains
# are local, use only the cache and never modify a Windows trust store.
[CmdletBinding()]
param()
Set-StrictMode -Version 3.0
$ErrorActionPreference = 'Stop'
if (!$IsWindows -or $env:GITHUB_ACTIONS -ne 'true' -or $env:GITHUB_EVENT_NAME -ne 'push' -or
    $env:RUNNER_ENVIRONMENT -ne 'github-hosted') { throw 'Hosted comparison only' }

function Measure-InchikiLeaf($Certificate, $Anchor) {
    $chain = [Security.Cryptography.X509Certificates.X509Chain]::new()
    try {
        $policy = $chain.ChainPolicy
        $policy.DisableCertificateDownloads = $true
        $policy.RevocationMode = 'Offline'
        $policy.RevocationFlag = 'ExcludeRoot'
        [void]$policy.ApplicationPolicy.Add([Security.Cryptography.Oid]::new('1.3.6.1.5.5.7.3.1'))
        if ($null -ne $Anchor) {
            $policy.TrustMode = 'CustomRootTrust'
            [void]$policy.CustomTrustStore.Add($Anchor)
        }
        if ($chain.Build($Certificate)) { return 'Valid' }
        $codes = @($chain.ChainStatus | ForEach-Object { $_.Status.ToString() })
        $summary = $codes -join ','
        if ($summary -cmatch '\A[A-Za-z, ]{1,240}\z') { return $summary }
        return 'Unavailable'
    } finally { $chain.Dispose() }
}

$labels = 'public/TLSv1.3','public/TLSv1.2','public768/TLSv1.3','ipcn/TLSv1.3'
$leaves = @()
try {
    foreach ($label in $labels) {
        $line = [Console]::In.ReadLine()
        if (!$line -or $line.Length -gt 4096 -or $line -cnotmatch '\A[A-Za-z0-9+/]+={0,2}\z') {
            throw 'Invalid certificate input'
        }
        $raw = [Convert]::FromBase64String($line)
        $leaf = [Security.Cryptography.X509Certificates.X509CertificateLoader]::LoadCertificate($raw)
        $leaves += $leaf
        if ($leaf.HasPrivateKey -or [Convert]::ToBase64String($leaf.RawData) -cne $line -or
            !$leaf.MatchesHostname('127.0.0.1',$false,$false) -or
            !$leaf.MatchesHostname('localhost',$false,$false) -or
            $leaf.MatchesHostname('unrelated.invalid',$false,$false)) {
            throw 'Unexpected comparison identity'
        }
    }
    if ($null -ne [Console]::In.ReadLine()) { throw 'Surplus certificate input' }
    for ($i = 0; $i -lt $leaves.Count; ++$i) {
        $leaf = $leaves[$i]
        $system = Measure-InchikiLeaf $leaf $null
        $pinned = Measure-InchikiLeaf $leaf $leaf
        $other = Measure-InchikiLeaf $leaf $leaves[($i + 1) % $leaves.Count]
        Write-Output "RDP chain $($labels[$i]) name=matched system=$system exact=$pinned other=$other"
        if ($pinned -cne 'Valid' -or $other -cin 'Valid','Unavailable') {
            throw 'Unexpected chain comparison'
        }
    }
} finally {
    foreach ($leaf in $leaves) { $leaf.Dispose() }
}

# Separate reference measurement. A media signature does not authenticate
# the publisher of an embedded component. Never use this output to approve
# executable code, modify certificate stores, or save data from the stream.
function Test-InchikiComponent([string]$MediaPath, [string]$Machine, [string]$Key, [string]$Identity) {
    if (!('InchikiReadOnlyMsi' -as [type])) {
        Add-Type -Path (Join-Path $PSScriptRoot 'ReadOnlyMsi.cs')
    }
    $length, $expected = $Identity.Split(' ')
    [byte[]]$bytes = [InchikiReadOnlyMsi]::Read($MediaPath, $Key, [int]$length)
    try {
        $hash = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()
        if ($expected -cne $hash) { throw 'Independent MSI stream digest mismatch' }
        $status = 'Unavailable'
        $kind = 'None'
        $certificate = 'none'
        $stamped = $false
        $publisher = 'unknown'
        # Content support depends on the OS subject provider. Record an
        # unsupported result without falling back to a temporary DLL.
        try {
            $sig = Get-AuthenticodeSignature -SourcePathOrExtension 'dll' -Content $bytes -ErrorAction Stop
            $status = $sig.Status.ToString()
            $kind = $sig.SignatureType.ToString()
            if ($sig.SignerCertificate) {
                $signer = $sig.SignerCertificate
                $certificate = $signer.GetCertHashString([Security.Cryptography.HashAlgorithmName]::SHA256)
                $stamped = $null -ne $sig.TimeStamperCertificate
                $type = [Security.Cryptography.X509Certificates.X509NameType]::SimpleName
                $publisher = if ($signer.GetNameInfo($type, $false) -ceq 'Tailscale Inc.') {
                    'Tailscale'
                } else { 'other' }
            }
        } catch {
            $status = 'Unavailable'
            $kind = 'None'
        }
        $valid = $status -ceq 'Valid' -and $kind -ceq 'Authenticode' -and
            $certificate -cmatch '\A[A-F0-9]{64}\z'
        Write-Host "MSI component cpu=$Machine key=$Key sha256=$hash status=$status type=$kind verified=$valid publisher=$publisher cert_sha256=$certificate timestamp_present=$stamped executed=False"
        if ($env:GITHUB_ACTIONS -eq 'true') {
            Write-Host "::notice title=MSI component::$Machine $Key $status $kind verified=$valid"
        }
        if (!$valid) {
            Write-Warning "No independent Windows signature validation for $Machine $Key"
        }
    } finally {
        [Array]::Clear($bytes, 0, $bytes.Length)
    }
}

# Only report a verified signer for a policy-approved embedded signature.
# The subject provider may reject a memory blob even for a signed PE.
function Get-InchikiMemorySignature([byte[]]$Bytes, [string]$Hint) {
    $result = [pscustomobject]@{
        Status = 'Unavailable'
        Kind = 'None'
        Verified = $false
        Certificate = 'none'
        Stamped = $false
        Publisher = 'unknown'
    }
    try {
        $sig = Get-AuthenticodeSignature -SourcePathOrExtension $Hint -Content $Bytes -ErrorAction Stop
        if ($null -eq $sig) { return $result }
        $status = $sig.Status.ToString()
        $kind = $sig.SignatureType.ToString()
        if ($sig.SignerCertificate) {
            $signer = $sig.SignerCertificate
            $result.Certificate = $signer.GetCertHashString([Security.Cryptography.HashAlgorithmName]::SHA256)
            $result.Stamped = $null -ne $sig.TimeStamperCertificate
            $type = [Security.Cryptography.X509Certificates.X509NameType]::SimpleName
            $result.Publisher = if ($signer.GetNameInfo($type, $false) -ceq 'Tailscale Inc.') {
                'Tailscale'
            } else { 'other' }
        }
        $result.Status = $status
        $result.Kind = $kind
        $result.Verified = $status -ceq 'Valid' -and $kind -ceq 'Authenticode' -and
            $result.Certificate -cmatch '\A[A-F0-9]{64}\z'
    } catch {
        $result.Verified = $false
    }
    return $result
}

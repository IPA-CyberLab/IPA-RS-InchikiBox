# Windows reference only. Verify one RFC 3161 token on the actual signer.
# A bound timestamp and two offline chain results are separate observations.
# They never change Authenticode status or the runtime's approval list.
function Read-InchikiStamp([byte[]]$Bytes) {
    if (!$Bytes.Length -or $Bytes.Length -gt 1MB) { return $null }
    $memory = [ReadOnlyMemory[byte]]::new($Bytes)
    [Security.Cryptography.Pkcs.Rfc3161TimestampToken]$token = $null
    [int]$used = 0
    if (![Security.Cryptography.Pkcs.Rfc3161TimestampToken]::TryDecode(
            $memory, [ref]$token, [ref]$used) -or $used -ne $Bytes.Length) { return $null }
    return $token
}

function Get-InchikiStamp($Cms, $Signer, [switch]$CheckOnline) {
    $info = [pscustomobject]@{
        Stage = 'Absent'
        When = 'unmeasured'
        InTime = 'unmeasured'
        Authority = 'unmeasured'
        Publisher = 'unmeasured'
        Error = 'none'
    }
    try {
        $raw = $null
        foreach ($attribute in $Signer.UnsignedAttributes) {
            if ($attribute.Oid.Value -ceq '1.3.6.1.4.1.311.3.3.1') {
                if ($null -ne $raw -or $attribute.Values.Count -ne 1) {
                    $info.Stage = 'Multiple'
                    return $info
                }
                $raw = $attribute.Values[0].RawData
            } elseif ($attribute.Oid.Value -in '1.3.6.1.4.1.311.3.3.2','1.2.840.113549.1.9.6') {
                $info.Stage = 'Unsupported'
                return $info
            }
        }
        if ($null -eq $raw) { return $info }
        $info.Stage = 'Decode'
        $token = Read-InchikiStamp $raw
        if ($null -eq $token) { return $info }
        $info.Stage = 'Unconfirmed'
        [Security.Cryptography.X509Certificates.X509Certificate2]$tsa = $null
        if (!$token.VerifySignatureForSignerInfo($Signer, [ref]$tsa, $Cms.Certificates) -or
            $null -eq $tsa) { return $info }
        $when = $token.TokenInfo.Timestamp.UtcDateTime
        $info.When = $when.ToString("yyyy-MM-dd'T'HH:mm:ss'Z'", [Globalization.CultureInfo]::InvariantCulture)
        $info.InTime = $when -ge $Signer.Certificate.NotBefore.ToUniversalTime() -and
            $when -le $Signer.Certificate.NotAfter.ToUniversalTime()
        $info.Stage = 'Bound'
        $authority = $token.AsSignedCms()
        $info.Authority = Get-InchikiCertificateChain $authority $tsa '1.3.6.1.5.5.7.3.8' $when -CheckOnline:$CheckOnline
        $info.Publisher = Get-InchikiCertificateChain $Cms $Signer.Certificate '1.3.6.1.5.5.7.3.3' $when -CheckOnline:$CheckOnline
    } catch {
        $info.Error = $_.Exception.GetBaseException().GetType().Name
    }
    return $info
}

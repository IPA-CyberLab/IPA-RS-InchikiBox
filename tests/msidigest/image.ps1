# Windows reference only. Measure integrity separately from OS policy.
# No certificate stores are modified, and no code is mapped for execution.
# Decline multiple WIN_CERTIFICATEs, gaps and overlays rather than guessing
# which byte ranges the platform's Authenticode provider would include.
function Get-InchikiImageLayout([byte[]]$Bytes) {
    if ($Bytes.Length -lt 512 -or $Bytes.Length -gt 32MB) { throw 'Bad PE size' }
    $stream = [IO.MemoryStream]::new($Bytes, $false)
    try {
        $reader = [Reflection.PortableExecutable.PEReader]::new($stream)
        try {
            $headers = $reader.PEHeaders
            $pe = $headers.PEHeader
            $start = [long]$headers.PEHeaderStartOffset
            $skip = switch ([int]$pe.Magic) {
                267 { 128 }
                523 { 144 }
                default { throw 'PE32 or PE32+ required' }
            }
            $end = [long]$pe.SizeOfHeaders
            if ($start -lt 88 -or $pe.NumberOfRvaAndSizes -lt 5 -or $start + $skip + 8 -gt $end -or
                $end -gt $Bytes.Length -or $headers.CoffHeader.SizeOfOptionalHeader -lt $skip + 8 -or
                $headers.SectionHeaders.Length -lt 1 -or $headers.SectionHeaders.Length -gt 96 -or
                $start + $headers.CoffHeader.SizeOfOptionalHeader + 40 * $headers.SectionHeaders.Length -gt $end) {
                throw 'PE headers out of bounds'
            }
            $cert = $pe.CertificateTableDirectory
            $offset = [long]$cert.RelativeVirtualAddress
            $size = [long]$cert.Size
            if (!$offset -and !$size) { return $null }
            if ($offset -lt $end -or ($offset % 8) -or $size -lt 16 -or $size -gt 1MB -or
                ($size % 8) -or $offset + $size -ne $Bytes.Length) { throw 'Certificate table layout' }
            foreach ($section in ($headers.SectionHeaders | Sort-Object PointerToRawData)) {
                if ($section.SizeOfRawData -eq 0) { continue }
                if ($section.PointerToRawData -ne $end -or $section.SizeOfRawData -lt 0) {
                    throw 'Non-contiguous image data'
                }
                $end += $section.SizeOfRawData
                if ($end -gt $offset) { throw 'Section overlaps certificate table' }
            }
            if ($end -ne $offset) { throw 'Extra image data' }
            $length = [long][BitConverter]::ToUInt32($Bytes, $offset)
            if ($length -lt 9 -or $length -gt $size -or $size - $length -gt 7 -or
                [BitConverter]::ToUInt16($Bytes, $offset + 4) -ne 0x200 -or
                [BitConverter]::ToUInt16($Bytes, $offset + 6) -ne 2) { throw 'WIN_CERTIFICATE layout' }
            $memory = [ReadOnlyMemory[byte]]::new($Bytes, ($offset + 8), ($length - 8))
            $der = [System.Formats.Asn1.AsnReader]::new($memory, [System.Formats.Asn1.AsnEncodingRules]::DER)
            $block = $der.ReadEncodedValue()
            $after = $offset + 8 + $block.Length
            if ($Bytes.Length - $after -gt 7) { throw 'Multiple or oversized records' }
            for ($i = $after; $i -lt $Bytes.Length; $i++) {
                if ($Bytes[$i]) { throw 'Invalid alignment padding' }
            }
            return [pscustomobject]@{
                Checksum = [int]($start + 64)
                Directory = [int]($start + $skip)
                End = [int]$offset
                Certificate = $block.ToArray()
            }
        } finally { $reader.Dispose() }
    } finally { $stream.Dispose() }
}

function Get-InchikiImageHash([byte[]]$Bytes, $Layout) {
    $algorithm = [Security.Cryptography.HashAlgorithmName]::SHA256
    $hash = [Security.Cryptography.IncrementalHash]::CreateHash($algorithm)
    try {
        $hash.AppendData($Bytes, 0, $Layout.Checksum)
        $post = $Layout.Checksum + 4
        $hash.AppendData($Bytes, $post, ($Layout.Directory - $post))
        $post = $Layout.Directory + 8
        $hash.AppendData($Bytes, $post, ($Layout.End - $post))
        return [Convert]::ToHexString($hash.GetHashAndReset())
    } finally { $hash.Dispose() }
}

. "$PSScriptRoot/stamp.ps1"

# Explicit EKU and verification time. An offline chain check alone cannot
# implement OS Authenticode policy, including historical revocation.
function Get-InchikiCertificateChain($Cms, $Certificate, [string]$Purpose, $At, [switch]$CheckOnline) {
    $chain = [Security.Cryptography.X509Certificates.X509Chain]::new()
    try {
        $policy = $chain.ChainPolicy
        $policy.DisableCertificateDownloads = $true
        $policy.RevocationMode = [Security.Cryptography.X509Certificates.X509RevocationMode]::Offline
        if ($CheckOnline) {
            # Online only permits the platform revocation provider. Do not fetch
            # missing issuer certificates through AIA or relax verification.
            $policy.UrlRetrievalTimeout = [TimeSpan]::FromSeconds(6)
            $policy.RevocationMode = [Security.Cryptography.X509Certificates.X509RevocationMode]::Online
        }
        $policy.RevocationFlag = [Security.Cryptography.X509Certificates.X509RevocationFlag]::ExcludeRoot
        $policy.VerificationFlags = [Security.Cryptography.X509Certificates.X509VerificationFlags]::NoFlag
        if ($null -ne $At) { $policy.VerificationTime = $At }
        $null = $policy.ApplicationPolicy.Add([Security.Cryptography.Oid]::new($Purpose))
        $policy.ExtraStore.AddRange($Cms.Certificates)
        if ($chain.Build($Certificate)) { return 'Valid' }
        $codes = @($chain.ChainStatus | ForEach-Object { $_.Status.ToString() })
        if (!$codes.Count) { return 'Failed' }
        return ($codes -join ',')
    } catch {
        return 'Unavailable'
    } finally { $chain.Dispose() }
}

# Read only the exact PE SHA-256 variant of SPC_INDIRECT_DATA_CONTENT.
# SignedCms can expose PKCS#7 data with or without its outer SEQUENCE.
function Get-InchikiIndirectHash([byte[]]$Data) {
    if ($Data.Length -lt 50 -or $Data.Length -gt 65536) { throw 'Indirect data length' }
    $memory = [ReadOnlyMemory[byte]]::new($Data)
    $fields = [System.Formats.Asn1.AsnReader]::new($memory, [System.Formats.Asn1.AsnEncodingRules]::DER)
    $first = $fields.ReadSequence()
    if (!$fields.HasData) {
        $fields = $first
        $first = $fields.ReadSequence()
    }
    if ($first.ReadObjectIdentifier() -cne '1.3.6.1.4.1.311.2.1.15') { throw 'Expected PE image data' }
    if ($first.HasData) { $null = $first.ReadEncodedValue() }
    $first.ThrowIfNotEmpty()
    $digest = $fields.ReadSequence()
    $fields.ThrowIfNotEmpty()
    $algorithm = $digest.ReadSequence()
    if ($algorithm.ReadObjectIdentifier() -cne '2.16.840.1.101.3.4.2.1') { throw 'Expected SHA-256' }
    if ($algorithm.HasData) { $algorithm.ReadNull() }
    $algorithm.ThrowIfNotEmpty()
    $bytes = $digest.ReadOctetString()
    $digest.ThrowIfNotEmpty()
    if ($bytes.Length -ne 32) { throw 'Expected a SHA-256 digest' }
    return [Convert]::ToHexString($bytes)
}

function Get-InchikiImageIntegrity([byte[]]$Bytes, [switch]$CompareRevocation) {
    $result = [pscustomobject]@{
        Stage = 'Layout'
        Certificate = 'none'
        Signature = $false
        Equal = $false
        Type = 'none'
        Chain = 'Unmeasured'
        Stamp = $null
        Online = $null
    }
    try {
        $layout = Get-InchikiImageLayout $Bytes
        if ($null -eq $layout) {
            $result.Stage = 'Absent'
            return $result
        }
        $result.Stage = 'Decode'
        $cms = [Security.Cryptography.Pkcs.SignedCms]::new()
        $cms.Decode($layout.Certificate)
        $result.Stage = 'Signer'
        if ($cms.Detached -or $cms.SignerInfos.Count -ne 1 -or !$cms.SignerInfos[0].Certificate -or
            $cms.ContentInfo.ContentType.Value -cne '1.3.6.1.4.1.311.2.1.4') { return $result }
        $signer = $cms.SignerInfos[0]
        $result.Certificate = $signer.Certificate.GetCertHashString([Security.Cryptography.HashAlgorithmName]::SHA256)
        $result.Stage = 'Signature'
        # Only CMS signature integrity. Never supply this to a trust decision.
        $cms.CheckSignature($true)
        $result.Signature = $true
        $result.Chain = Get-InchikiCertificateChain $cms $signer.Certificate '1.3.6.1.5.5.7.3.3' $null
        $result.Stamp = Get-InchikiStamp $cms $signer
        $result.Stage = 'Indirect'
        $stored = Get-InchikiIndirectHash $cms.ContentInfo.Content
        $result.Stage = 'Image'
        $actual = Get-InchikiImageHash $Bytes $layout
        $result.Equal = $stored -ceq $actual
        $result.Stage = if ($result.Equal) { 'Match' } else { 'Mismatch' }
        # Only after independent media, stream, CMS, timestamp and PE checks.
        # The default control run and all local-file profiles remain offline.
        if ($CompareRevocation -and $result.Equal -and $result.Stamp.Stage -ceq 'Bound' -and
            $result.Stamp.InTime -eq $true -and $result.Stamp.Error -ceq 'none') {
            $result.Online = Get-InchikiStamp $cms $signer -CheckOnline
        }
    } catch {
        $result.Type = $_.Exception.GetBaseException().GetType().Name
    }
    return $result
}

function Write-InchikiIntegrity([string]$Name, $Result) {
    if ($null -ne $Result.Stamp) {
        $stamp = $Result.Stamp
        Write-Host "PE timestamp name=$Name stage=$($stamp.Stage) time=$($stamp.When) in_signer_dates=$($stamp.InTime) authority_chain=$($stamp.Authority) publisher_chain=$($stamp.Publisher) error=$($stamp.Error) trust=unassessed"
    }
    Write-Host "PE integrity name=$Name stage=$($Result.Stage) cms=$($Result.Signature) image_hash=$($Result.Equal) error=$($Result.Type) current_offline_chain=$($Result.Chain) cert_sha256=$($Result.Certificate) trust=unassessed"
}

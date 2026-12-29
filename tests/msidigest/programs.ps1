# Windows comparison hosts only. The caller has checked and locked the
# public MSI. No INSTALL, DLL loading from the package or process launch.
function Test-InchikiCabinetPrograms([string]$MediaPath, [string]$Machine) {
    $root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../../build/tmp'))
    if (!$IsWindows -or !$root.Equals($env:TEMP, [StringComparison]::OrdinalIgnoreCase) -or
        ([IO.File]::GetAttributes($root) -band [IO.FileAttributes]::ReparsePoint)) {
        throw 'Expected the comparison workspace'
    }
    if (!('InchikiReadOnlyMsi' -as [type])) { Add-Type -Path "$PSScriptRoot/ReadOnlyMsi.cs" }
    if (!('InchikiCabinetCheck' -as [type])) { Add-Type -Path "$PSScriptRoot/CabinetCheck.cs" }
    $n = switch ($Machine) {
        'amd64' { 36998936 }
        'arm64' { 43871696 }
        default { throw 'Unexpected MSI' }
    }
    $rows = @(Get-Content -LiteralPath "$PSScriptRoot/programs.txt" |
        Where-Object { $_.StartsWith("$Machine ", [StringComparison]::Ordinal) })
    if ($rows.Length -ne 3) { throw 'Missing program references' }
    $folder = [IO.Directory]::CreateTempSubdirectory('ib-progs-')
    $cab = Join-Path $folder.FullName 'data.cab'
    $owned = $false
    try {
        if (!$folder.Parent.FullName.Equals($root, [StringComparison]::OrdinalIgnoreCase) -or
            ($folder.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw 'Unexpected temporary directory'
        }
        [byte[]]$payload = [InchikiReadOnlyMsi]::ReadCabinet($MediaPath, $n)
        $output = [IO.File]::Open($cab, 'CreateNew', 'Write', 'None')
        $owned = $true
        try { $output.Write($payload, 0, $n) } finally { $output.Dispose() }
        $locked = [IO.File]::Open($cab, 'Open', 'Read', 'Read')
        try {
            $expected = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($payload))
            $actual = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($locked))
            if ($locked.Length -ne $n -or $actual -cne $expected) { throw 'Cabinet changed' }
            foreach ($row in $rows) {
                if ($row -cnotmatch '\A(?:amd64|arm64) (ClientGUIx64|ClientCmd|Service) ([1-9][0-9]{7}) ([0-9a-f]{64})\z') {
                    throw 'Invalid program reference'
                }
                $key, $count, $digest = $Matches[1], [int]$Matches[2], $Matches[3]
                $file = Join-Path $folder.FullName ([Guid]::NewGuid().ToString('N') + '.exe')
                try {
                    [InchikiCabinetCheck]::Extract($cab, $key, $count, $file)
                    if ([IO.File]::GetAttributes($file) -band [IO.FileAttributes]::ReparsePoint) {
                        throw 'Unexpected program link'
                    }
                    $inputFile = [IO.File]::Open($file, 'Open', 'Read', 'Read')
                    try {
                        if ($inputFile.Length -ne $count) { throw 'Invalid program size' }
                        $bytes = [byte[]]::new($count)
                        $inputFile.ReadExactly($bytes, 0, $count)
                        $hash = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes))
                        if ($hash.ToLowerInvariant() -cne $digest) { throw 'Program hash mismatch' }
                        $sig = Get-AuthenticodeSignature -LiteralPath $file -ErrorAction Stop
                        $type = [Security.Cryptography.X509Certificates.X509NameType]::SimpleName
                        $sha = [Security.Cryptography.HashAlgorithmName]::SHA256
                        if ($sig.Status -ne 'Valid' -or $sig.SignatureType -ne 'Authenticode' -or
                            !$sig.TimeStamperCertificate -or !$sig.SignerCertificate -or
                            $sig.SignerCertificate.GetNameInfo($type, $false) -cne 'Tailscale Inc.') {
                            throw "Invalid Windows program signature $Machine $key status=$($sig.Status)"
                        }
                        $result = Get-InchikiImageIntegrity $bytes -CompareRevocation
                        Write-InchikiIntegrity "$Machine-$key" $result
                        $online = $result.Online
                        Write-Host "MSI program cpu=$Machine key=$key size=$count sha256=$digest executed=False windows=$($sig.Status) authority=$($online.Authority) publisher=$($online.Publisher)"
                        if ($result.Stage -cne 'Match' -or !$result.Signature -or !$result.Equal -or
                            $result.Certificate -cne $sig.SignerCertificate.GetCertHashString($sha) -or
                            $result.Stamp.Stage -cne 'Bound' -or !$result.Stamp.InTime -or
                            $online.Stage -cne 'Bound' -or $online.When -cne $result.Stamp.When -or
                            $online.Error -cne 'none' -or $online.Authority -cne 'Valid' -or
                            $online.Publisher -cne 'Valid') { throw "Unconfirmed program integrity $Machine $key" }
                    } finally { $inputFile.Dispose() }
                } finally { [IO.File]::Delete($file) }
            }
        } finally { $locked.Dispose() }
    } finally {
        if ($owned) { [IO.File]::Delete($cab) }
        [IO.Directory]::Delete($folder.FullName, $false)
    }
}

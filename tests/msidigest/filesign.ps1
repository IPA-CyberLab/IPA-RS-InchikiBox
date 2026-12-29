# Optional reference-only policy comparison on a disposable Windows runner.
# Call only after checking the pinned distribution, Binary row, CMS, image
# hash and timestamp. Nothing from this directory is loaded or published.
function Test-InchikiFileSignature([byte[]]$Contents, [string]$Digest,
    [string]$Certificate, [string]$Machine, [string]$Key) {
    $workspace = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../../build/tmp'))
    if (!$IsWindows -or !$workspace.Equals($env:TEMP, [StringComparison]::OrdinalIgnoreCase) -or
        ([IO.File]::GetAttributes($workspace) -band [IO.FileAttributes]::ReparsePoint) -ne 0 -or
        $Digest -cnotmatch '\A[a-f0-9]{64}\z' -or $Certificate -cnotmatch '\A[A-F0-9]{64}\z' -or
        $Contents.Length -lt 512 -or $Contents.Length -gt 4MB) {
        throw 'Expected a bounded component inside the comparison workspace'
    }
    $folder = [IO.Directory]::CreateTempSubdirectory('ib-sign-')
    $owned = $false
    $path = Join-Path $folder.FullName ([Guid]::NewGuid().ToString('N') + '.dll')
    try {
        if (!$folder.Parent.FullName.Equals($workspace, [StringComparison]::OrdinalIgnoreCase) -or
            ($folder.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
            throw 'Unexpected Windows verification directory'
        }
        $writer = [IO.File]::Open($path, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write,
            [IO.FileShare]::None)
        $owned = $true
        try { $writer.Write($Contents, 0, $Contents.Length) } finally { $writer.Dispose() }
        if (([IO.File]::GetAttributes($path) -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
            throw 'Unexpected signature input link'
        }
        $locked = [IO.File]::Open($path, [IO.FileMode]::Open, [IO.FileAccess]::Read,
            [IO.FileShare]::Read)
        try {
            $sha = [Security.Cryptography.HashAlgorithmName]::SHA256
            $actual = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($locked))
            if ($locked.Length -ne $Contents.Length -or $actual.ToLowerInvariant() -cne $Digest) {
                throw 'Signature subject changed'
            }
            $sig = Get-AuthenticodeSignature -LiteralPath $path -ErrorAction Stop
            $status = $sig.Status.ToString()
            $kind = $sig.SignatureType.ToString()
            $same = $null -ne $sig.SignerCertificate -and
                $sig.SignerCertificate.GetCertHashString($sha) -ceq $Certificate
            $stamped = $null -ne $sig.TimeStamperCertificate
            Write-Host "MSI file policy cpu=$Machine key=$Key status=$status type=$kind same_signer=$same timestamp=$stamped executed=False"
            if (!$same -or !$stamped -or $status -cne 'Valid' -or $kind -cne 'Authenticode') {
                throw 'The Windows path provider did not confirm the embedded signer and timestamp'
            }
        } finally { $locked.Dispose() }
    } finally {
        if ($owned) { [IO.File]::Delete($path) }
        [IO.Directory]::Delete($folder.FullName, $false)
    }
}

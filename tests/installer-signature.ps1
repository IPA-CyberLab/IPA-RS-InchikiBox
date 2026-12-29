# Windows reference only. Never open an installation session. The optional
# file policy test uses temporary private subjects and never loads a DLL.
[CmdletBinding()]
param([switch]$FetchPublicMedia, [switch]$CompareRevocation, [switch]$CompareUtility,
    [switch]$FilePolicy, [switch]$CompareBundle, [switch]$ComparePrograms)
if ($ComparePrograms -and (!$FetchPublicMedia -or $CompareUtility -or $CompareBundle -or
    $FilePolicy -or $CompareRevocation)) {
    throw 'Use a separate program check for the pinned current MSI'
}
if ($CompareBundle -and (!$FetchPublicMedia -or $FilePolicy -or $CompareRevocation -or $CompareUtility)) {
    throw 'Run the bundle comparison separately against the pinned public file'
}
if ($FilePolicy -and (!$FetchPublicMedia -or !$CompareRevocation)) {
    throw 'File comparison requires the authenticated public media profile'
}
if ($CompareRevocation -and !$FetchPublicMedia) {
    throw 'Online comparison requires the pinned public media profile'
}
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/workspace.ps1"
. "$PSScriptRoot/msidigest/compare.ps1"
. "$PSScriptRoot/msidigest/subject.ps1"
. "$PSScriptRoot/msidigest/image.ps1"
. "$PSScriptRoot/msidigest/verify.ps1"
. "$PSScriptRoot/msidigest/filesign.ps1"

function Copy-InchikiPublicMsi([string]$Name, [IO.Stream]$OutStream, [long]$Bytes) {
    $handler = [Net.Http.HttpClientHandler]::new()
    $handler.AllowAutoRedirect = $false
    $handler.UseCookies = $false
    $handler.UseDefaultCredentials = $false
    $client = [Net.Http.HttpClient]::new($handler)
    $limit = [Threading.CancellationTokenSource]::new([TimeSpan]::FromSeconds(180))
    try {
        $url = [Uri]::new("https://pkgs.tailscale.com/stable/$Name")
        $reply = $client.GetAsync($url, [Net.Http.HttpCompletionOption]::ResponseHeadersRead,
            $limit.Token).GetAwaiter().GetResult()
        try {
            if ([int]$reply.StatusCode -ne 200 -or
                ($null -ne $reply.Content.Headers.ContentLength -and
                $reply.Content.Headers.ContentLength -ne $Bytes)) { throw 'Unexpected media response' }
            $inputStream = $reply.Content.ReadAsStream($limit.Token)
            $block = [byte[]]::new(65536)
            $total = 0L
            while ($true) {
                $n = $inputStream.ReadAsync($block, 0, $block.Length, $limit.Token).GetAwaiter().GetResult()
                if (!$n) { break }
                $total += $n
                if ($total -gt $Bytes) { throw 'Oversized media response' }
                $OutStream.Write($block, 0, $n)
            }
            if ($total -ne $Bytes) { throw 'Incomplete media response' }
        } finally { $reply.Dispose() }
    } finally {
        $limit.Dispose()
        $client.Dispose()
    }
}

function Test-InchikiMsiIdentity([IO.Stream]$Stream, [long]$Bytes, [string]$Expected) {
    $Stream.Position = 0
    if ($Stream.Length -ne $Bytes) { return $false }
    $hash = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($Stream))
    return $hash -ceq $Expected
}

$prior = Enter-InchikiWorkspace
$owned = $false
try {
    $native = [Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString()
    if ([Runtime.InteropServices.RuntimeInformation]::ProcessArchitecture.ToString() -ne $native) {
        throw 'Native comparison process required'
    }
    switch ($native) {
        'X64' {
            $cpu = 'amd64'
            $bytes = 171610112L
            $expected = '9B7BEF47BC3B6EB717118FC591413321EB0737C59B801C5347EC71DD25CAB38B'
        }
        'Arm64' {
            $cpu = 'arm64'
            $bytes = 178188288L
            $expected = 'A1EEE062B29E7CB4464E212D29AA7F2C7DAD526BA2AC710D1D8070515E0B0E99'
        }
        default { throw 'Unknown reference architecture' }
    }
    # Check the utility supplied in a separate signed distribution.
    # Only this component is common to the two profiles. The product
    # action DLL is release-specific and must not be substituted.
    $version = '1.106.6'
    if ($CompareUtility) {
        $version = '1.106.5'
        if ($cpu -ceq 'amd64') {
            $bytes = 171614208L
            $expected = 'D1AC89D55BBC069F17EDC3B8F6CB5F22C279B91B39BEC9B6C3BDA0DE9E9AEB9D'
        } else {
            $bytes = 178192384L
            $expected = '159420FBEC0C1DF5C3B60680E8B29C70053EC41053CB3E2538290F93A8F5159A'
        }
    }
    $name = "tailscale-setup-$version-$cpu.msi"
    $suffix = '.msi'
    if ($CompareBundle) {
        # The full offline installer is a different signed distribution.
        # Only read and verify it. Never launch it, including for extraction.
        $name = "tailscale-setup-full-$version.exe"
        $suffix = '.exe'
        $bytes = 362899640L
        $expected = 'AB034EFF1F5B85F0D0EF884DE7E9607178533E5D850207E77E2B4DBEDFCEB987'
    }
    # Negative controls use only a private in-memory test sequence.
    $sample = [IO.MemoryStream]::new([byte[]](1,2,3))
    try {
        if ((Test-InchikiMsiIdentity $sample 3 $expected) -or
            (Test-InchikiMsiIdentity $sample $bytes $expected)) { throw 'Invalid input accepted' }
    } finally { $sample.Dispose() }
    if ($FetchPublicMedia) {
        $file = Join-Path $env:TEMP ("msi-" + [Guid]::NewGuid().ToString('N') + $suffix)
        $save = [IO.File]::Open($file, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write,
            [IO.FileShare]::None)
        $owned = $true
        try { Copy-InchikiPublicMsi $name $save $bytes } finally { $save.Dispose() }
    } else {
        $file = Join-Path $env:TEMP $name
    }
    if (([IO.File]::GetAttributes($file) -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
        throw 'Unexpected media link'
    }
    # Keep the pinned file open without sharing writes or deletions while
    # Windows verifies the embedded signature using the current trust policy.
    $locked = [IO.File]::Open($file, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::Read)
    try {
        if (!(Test-InchikiMsiIdentity $locked $bytes $expected)) { throw 'Media identity mismatch' }
        $sig = Get-AuthenticodeSignature -LiteralPath $file
        $status = $sig.Status.ToString()
        $kind = $sig.SignatureType.ToString()
        if (!$CompareBundle) {
            Write-Host "MSI reference cpu=$cpu version=$version bytes=$bytes sha256=$expected type=$kind status=$status"
        }
        if ($status -cne 'Valid' -or $kind -cne 'Authenticode' -or !$sig.SignerCertificate) {
            throw 'Windows did not validate the embedded signature'
        }
        $signer = $sig.SignerCertificate
        $nameType = [Security.Cryptography.X509Certificates.X509NameType]::SimpleName
        $publisher = $signer.GetNameInfo($nameType, $false)
        if ($publisher -cne 'Tailscale Inc.') { throw 'Unexpected media publisher' }
        $id = $signer.GetCertHashString([Security.Cryptography.HashAlgorithmName]::SHA256)
        $stamped = $null -ne $sig.TimeStamperCertificate
        if ($CompareBundle) {
            # Pin the independently observed leaf of both signed 1.106.6 MSI packages.
            if (!$stamped -or $id -cne 'E5A8E8BFF302C4690B693F0D437FBA183FB1ACC49EB00E551DD2705E003949E2') {
                throw 'Unexpected signing certificate or missing timestamp'
            }
            Write-Host "Bundle version=$version bytes=$bytes sha256=$expected type=$kind status=$status"
            Write-Host "Bundle publisher=$publisher cert_sha256=$id timestamp_present=$stamped executed=False"
            return
        }
        Write-Host "MSI signer cpu=$cpu publisher=$publisher cert_sha256=$id timestamp_present=$stamped executed=False"
        if ($env:GITHUB_ACTIONS -eq 'true') {
            Write-Host "::notice title=MSI signature::$cpu $version $status $kind cert_sha256=$id timestamp_present=$stamped"
        }
        if ($ComparePrograms) {
            if (!$stamped -or $id -cne 'E5A8E8BFF302C4690B693F0D437FBA183FB1ACC49EB00E551DD2705E003949E2') {
                throw 'Unexpected MSI signer or missing timestamp'
            }
            . "$PSScriptRoot/msidigest/programs.ps1"
            Test-InchikiCabinetPrograms $file $cpu
            return
        }
        Test-InchikiBinaryStreams $cpu $file -CompareRevocation:$CompareRevocation -UtilityOnly:$CompareUtility -FilePolicy:$FilePolicy
    } finally { $locked.Dispose() }
} finally {
    try { if ($owned) { [IO.File]::Delete($file) } }
    finally { Exit-InchikiWorkspace $prior }
}

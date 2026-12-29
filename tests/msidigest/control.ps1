# Exercise the same read-only provider used for MSI streams. Use installed
# files as controls on the Windows reference machine, never copy a PE out.
[CmdletBinding()]
param()
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/../workspace.ps1"
. "$PSScriptRoot/subject.ps1"
. "$PSScriptRoot/image.ps1"

function Test-InchikiSubject([string]$Directory, [string]$Name, [bool]$Signed) {
    $path = Join-Path $Directory $Name
    if ($Signed -and ![IO.File]::Exists($path)) { return $false }
    if ([IO.File]::GetAttributes($path) -band [IO.FileAttributes]::ReparsePoint) {
        throw 'Unexpected control link'
    }
    $file = [IO.File]::Open($path, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::Read)
    try {
        if ($file.Length -lt 512 -or $file.Length -gt 32MB) { throw 'Unexpected control size' }
        $pathSig = Get-AuthenticodeSignature -LiteralPath $path -ErrorAction Stop
        $status = $pathSig.Status.ToString()
        $kind = $pathSig.SignatureType.ToString()
        if ($Signed) {
            if ($status -cne 'Valid' -or $kind -cne 'Authenticode' -or !$pathSig.SignerCertificate) {
                Write-Host "PE control skip=$Name path=$status kind=$kind"
                return $false
            }
            $expected = $pathSig.SignerCertificate.GetCertHashString([Security.Cryptography.HashAlgorithmName]::SHA256)
        } elseif ($status -cne 'NotSigned' -or $pathSig.SignerCertificate) {
            throw 'Invalid unsigned control'
        }
        [byte[]]$bytes = [byte[]]::new([int]$file.Length)
        try {
            $file.ReadExactly($bytes, 0, $bytes.Length)
            $hash = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()
            if (!$Signed) {
                $known = Get-Content -LiteralPath (Join-Path $Directory 'SHA256SUMS')
                if ($known -cnotcontains "$hash  $Name") { throw 'Unknown unsigned control' }
            }
            $measurement = Get-InchikiImageIntegrity $bytes
            Write-InchikiIntegrity $Name $measurement
            if (!$Signed) {
                if ($measurement.Stage -cne 'Absent') { throw 'Unexpected certificate in unsigned control' }
                # Offsets of our two fixed PE32+ controls. The expected image
                # hashes are computed separately from the Windows reader.
                $sample = [pscustomobject]@{ Checksum = 208; Directory = 288; End = $bytes.Length }
                $expectedHash = switch ($Name) {
                    'x86_64.exe' { '9FE47430ADCA9B35F1FBC308F79785C1A3FD24EA009773A178E69CBB62BA9ADD' }
                    'aarch64.exe' { 'E10379A212749D68C7B1392D96615555AD28B98CF165D21EE74061ED696AC724' }
                    default { throw 'Unknown control' }
                }
                $actualHash = Get-InchikiImageHash $bytes $sample
                if ($actualHash -cne $expectedHash) { throw 'Control image hash' }
                $fields = '300C060A2B06010401823702010F3031300D060960864801650304020105000420' + $actualHash
                foreach ($der in @($fields, ('3041' + $fields))) {
                    $found = Get-InchikiIndirectHash ([Convert]::FromHexString($der))
                    if ($found -cne $expectedHash) { throw 'Control indirect data' }
                }
                $bad = $false
                try { $null = Get-InchikiIndirectHash ([Convert]::FromHexString($fields + '00')) }
                catch { $bad = $true }
                if (!$bad) { throw 'Accepted trailing indirect data' }
            } elseif ($measurement.Stage -ceq 'Mismatch' -or
                ($measurement.Stage -ceq 'Match' -and $measurement.Certificate -cne $expected)) {
                throw 'Contradictory PE integrity result for signed control'
            } elseif ($measurement.Stage -cne 'Match') {
                Write-Warning "No PE integrity comparison for $Name"
            }
            $ext = [IO.Path]::GetExtension($Name)
            foreach ($hint in @($ext.Substring(1), $ext, "control$ext")) {
                $result = Get-InchikiMemorySignature $bytes $hint
                $verified = $result.Verified
                if ($verified -and (!$Signed -or $result.Certificate -cne $expected)) {
                    throw 'Inconsistent subject authentication'
                }
                Write-Host "PE control name=$Name path=$status kind=$kind hint=$hint content=$($result.Status) type=$($result.Kind) verified=$verified"
            }
            return $true
        } finally { [Array]::Clear($bytes, 0, $bytes.Length) }
    } finally { $file.Dispose() }
}

$before = Enter-InchikiWorkspace
try {
    # A syntactically empty DER SEQUENCE is not a timestamp token.
    if ($null -ne (Read-InchikiStamp ([byte[]](48,0)))) {
        throw 'Empty timestamp token accepted'
    }
    $cpu = [Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString()
    $self = switch ($cpu) {
        'X64' { 'x86_64.exe' }
        'Arm64' { 'aarch64.exe' }
        default { throw 'Unsupported subject architecture' }
    }
    Write-Host "PE control cpu=$cpu PowerShell=$($PSVersionTable.PSVersion) CLR=$([Environment]::Version)"
    if (!(Test-InchikiSubject $PSScriptRoot $self $false)) { throw 'Missing unsigned control' }
    $dll = $false
    foreach ($name in 'pwsh.dll','System.Management.Automation.dll','System.Private.CoreLib.dll') {
        if (Test-InchikiSubject $PSHOME $name $true) {
            $dll = $true
            break
        }
    }
    if (!$dll) { Write-Warning 'No verified DLL control available on this reference image' }
    if (!(Test-InchikiSubject $PSHOME 'pwsh.exe' $true)) {
        Write-Warning 'No verified EXE control available on this reference image'
    }
} finally { Exit-InchikiWorkspace $before }

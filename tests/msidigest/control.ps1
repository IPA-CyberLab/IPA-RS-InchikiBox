# Exercise the same read-only provider used for MSI streams. Use installed
# files as controls on the Windows reference machine, never copy a PE out.
[CmdletBinding()]
param()
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/../workspace.ps1"
. "$PSScriptRoot/subject.ps1"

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

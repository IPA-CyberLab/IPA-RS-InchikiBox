# Parse our one fixed local link via Windows Script Host. The synthetic
# target is never opened. Do not save a second shell-generated shortcut.
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
$bytes = [Convert]::FromHexString([IO.File]::ReadAllText("$PSScriptRoot/shelllink.hex").Trim())
$hash = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes))
if ($bytes.Length -ne 355 -or $hash -ne 'ccb4a93508e1c0e66012dccbb6cee1263ed2d50c219b853cd1e599d0ba5222d5') {
    throw 'Unexpected test link'
}
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../build/tmp'))
if (![IO.Path]::TrimEndingDirectorySeparator([IO.Path]::GetTempPath()).Equals(
    $root, [StringComparison]::OrdinalIgnoreCase)) {
    throw 'Run the link comparison from tests/reference.ps1'
}
$name = Join-Path $root ("link-{0}.lnk" -f [guid]::NewGuid())
$stream = [IO.File]::Open($name, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write)
try {
    try {
        $stream.Write($bytes, 0, $bytes.Length)
    } finally {
        $stream.Dispose()
    }
    $shell = New-Object -ComObject WScript.Shell
    $link = $shell.CreateShortcut($name)
    $ok = @(
        ($link.TargetPath -ieq 'C:\Inchiki\Launch\client.exe')
        ($link.Description -ceq '試験用リンク')
        ($link.WorkingDirectory.TrimEnd('\') -ieq 'C:\Inchiki\Launch')
        ($link.Arguments -ceq '--title "日本語"')
        ($link.IconLocation -imatch '^C:\\Inchiki\\Icons\\badge\.ico,\s*0$')
        ($link.WindowStyle -eq 1)
    )
    Write-Host "Shell link bytes=$($bytes.Length) sha256=$hash target,description,working,arguments,icon,show=$($ok -join ',')"
    if ($ok -contains $false) { throw 'Windows did not recover every field of the test link' }
} finally {
    [IO.File]::Delete($name)
}

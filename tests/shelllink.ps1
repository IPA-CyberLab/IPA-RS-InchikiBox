# Parse both fixed local links via Windows Script Host. The synthetic
# target is never opened. Do not save a second shell-generated shortcut.
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
foreach ($nameStem in @('shelllink', 'shelltarget')) {
    $bytes = [Convert]::FromHexString([IO.File]::ReadAllText("$PSScriptRoot/$nameStem.hex").Trim())
    $hash = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes))
    $literal = $nameStem -eq 'shelltarget'
    if ($literal) {
        if ($bytes.Length -ne 1143 -or $hash -ne '88121d7bfd452bb5a796e83465c7a0303497c1b38d16555b05ec6d6be84359fd') {
            throw 'Unexpected literal-path test link'
        }
    } elseif ($bytes.Length -ne 355 -or $hash -ne 'ccb4a93508e1c0e66012dccbb6cee1263ed2d50c219b853cd1e599d0ba5222d5') {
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
        # Preserve the observed en-US WSH result separately from the Unicode
        # IShellLinkW comparison. An empty path must not count as resolution.
        $observed = $ok -join ','
        Write-Host "WSH lengths=$($link.TargetPath.Length),$($link.Description.Length),$($link.Arguments.Length) fallback=$($link.Description -cmatch '^[?]+$')"
        $ansi = if ($literal) { 'True,False,True,False,True,True' } else { 'False,False,True,False,True,True' }
        if ($observed -cne 'True,True,True,True,True,True' -and $observed -cne $ansi) {
            throw "Unrecognized WSH result for $nameStem"
        }
    } finally {
        [IO.File]::Delete($name)
    }
}

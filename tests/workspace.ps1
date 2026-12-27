# PowerShell 7 on an authorized Windows comparison host. Keep the test
# directory and every temporary child inside this checkout. Resolve each
# component before creating the next one. Reject junctions and symlinks.
function Enter-InchikiWorkspace {
    if (!$IsWindows) { throw 'Windows reference only' }
    $path = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
    foreach ($component in 'build','tmp') {
        $path = Join-Path $path $component
        $info = [IO.Directory]::CreateDirectory($path)
        if (($info.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
            throw "No reparse points in comparison workspace $path"
        }
    }
    $before = @{}
    foreach ($name in 'TEMP','TMP','TMPDIR') {
        $before[$name] = [Environment]::GetEnvironmentVariable($name, 'Process')
    }
    try {
        $env:TEMP = $env:TMP = $env:TMPDIR = $path
        if (![IO.Path]::TrimEndingDirectorySeparator([IO.Path]::GetTempPath()).Equals(
            $path, [StringComparison]::OrdinalIgnoreCase)) {
            throw 'Temporary directory escaped the workspace'
        }
        return $before
    } catch {
        Exit-InchikiWorkspace $before
        throw
    }
}
function Exit-InchikiWorkspace([hashtable]$Before) {
    foreach ($name in 'TEMP','TMP','TMPDIR') {
        [Environment]::SetEnvironmentVariable($name, $Before[$name], 'Process')
    }
}

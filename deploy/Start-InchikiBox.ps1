# Optional operator command. Only for an SSH account which already owns
# its own unpacked kit. Never expose this admin connection to a tenant.
[CmdletBinding(DefaultParameterSetName = 'New')]
param(
    [Parameter(Mandatory = $true)][string]$Login,
    [Parameter(Mandatory = $true)][string]$Kit,
    [Parameter(ParameterSetName = 'New')][string]$Desktop = 'notes',
    [Parameter(ParameterSetName = 'Continue', Mandatory = $true)][string]$Resume,
    [ValidateRange(1,65535)][int]$SshPort = 22,
    [ValidateRange(1024,65535)][int]$LocalPort = 13389,
    [switch]$CheckOnly,
    [switch]$CheckTls,
    [switch]$ManagedTls,
    [switch]$TraceClient
)
Set-StrictMode -Version 3.0
$ErrorActionPreference = 'Stop'
$opener = Join-Path $PSScriptRoot 'Open-InchikiBox.ps1'
$sha = [Security.Cryptography.SHA256]::Create()
try { $hash = [BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes($opener))).Replace('-','') }
finally { $sha.Dispose() }
if ($hash -ne
    '192c66b733de763fb0e955d733e6b0eb77e3e1c927769a3c3c2bd0384e5d1516') {
    throw 'Unexpected local launcher.'
}

# Every variable included in the remote command is a single shell-safe
# ASCII word. In particular, neither ~ nor a user-supplied command is valid.
$testSocket = "$Kit/build/rdp.00000000/rdp"
if ($Kit -cnotmatch '\A(?:/[a-zA-Z0-9_-][a-zA-Z0-9_.-]*)+\z' -or $testSocket.Length -gt 107) {
    throw 'Expected a short absolute kit path, with no spaces or shell characters.'
}
# Reuse the login, socket and pinned client checks before opening either SSH connection.
$apps = @('notes','desk','desk720','calendar','diary','sticky','tray','stamp','courier','journal','worklog','iconarea','paper','notebook','panel','panelarm','meter','meterarm','inventory','inventoryarm')
if ($PSCmdlet.ParameterSetName -eq 'Continue') {
    if ($Resume -cnotmatch '\Abuild/([a-z]+|desk720)\.[a-zA-Z0-9]{8}\z' -or $Matches[1] -cnotin $apps) {
        throw 'Invalid saved desktop. Use the build/ name shown at startup.'
    }
    $Desktop = $Matches[1]
    $selection = @('resume',$Resume)
} else {
    if ($Desktop -cnotin $apps) { throw 'Unknown desktop.' }
    $selection = @('new',$Desktop)
}
$forward = @{Login=$Login; SshPort=$SshPort; LocalPort=$LocalPort; Tall=($Desktop -ceq 'desk720')}
& $opener @forward -CheckOnly -Socket $testSocket | Out-Null
$forward.ManagedTls = [bool]$ManagedTls
function Get-InchikiStartArgs {
    $words = $selection
    if ($ManagedTls) { $words = @('managed') + $words }
    return @('-4','-T','-F','none','-p',"$SshPort",'-o','BatchMode=yes','-o','ForwardAgent=no',
        '-o','ClearAllForwardings=yes','-o','StrictHostKeyChecking=yes','-o','UpdateHostKeys=no',
        '-o','ConnectTimeout=15',$Login,'cd',$Kit,'&&','exec','tools/rdp-start') + $words
}
# Read the four ASCII lines from tools/rdp-start. Never echo arbitrary
# stdout, pass a code in argv, or store credentials in a file.
function Read-InchikiStart([IO.Stream]$Stream, [int]$Milliseconds) {
    $prefix = 'RESUME tools/rdp-start '
    if ($ManagedTls) { $prefix += 'managed ' }
    $pattern = '\A' + $prefix + 'resume (build/(?:[a-z]+|desk720)\.[A-Za-z0-9]{8})\z'
    $watch = [Diagnostics.Stopwatch]::StartNew()
    $buffer = [byte[]]::new(512)
    $used = 0
    try {
        while ($used -lt $buffer.Length) {
            $task = $Stream.ReadAsync($buffer,$used,($buffer.Length - $used))
            $left = $Milliseconds - [int]$watch.ElapsedMilliseconds
            if ($left -le 0 -or !$task.Wait($left)) { throw 'Linux desktop startup timed out.' }
            if (!$task.Result) { throw 'Linux desktop exited during startup.' }
            $used += $task.Result
            for ($i = 0; $i -lt $used; $i++) {
                $b = $buffer[$i]
                if ($b -ne 10 -and ($b -lt 32 -or $b -gt 126)) { throw 'Invalid server message.' }
            }
            $lines = [Text.Encoding]::ASCII.GetString($buffer,0,$used).Split([char]10)
            if ($lines.Length -lt 5) { continue }
            if ($lines.Length -ne 5 -or $lines[4] -ne '' -or
                $lines[0] -cnotmatch $pattern) {
                throw 'Expected saved desktop name.'
            }
            $saved = $Matches[1]
            if (!$saved.StartsWith("build/$Desktop.",[StringComparison]::Ordinal) -or
                ($selection[0] -ceq 'resume' -and $saved -cne $selection[1])) {
                throw 'Unexpected saved desktop.'
            }
            if ($lines[1] -cnotmatch '\ATLS SHA-256 (?:[A-F0-9]{2}:){31}[A-F0-9]{2}\z' -or
                !$lines[2].StartsWith("RDP $Kit/",[StringComparison]::Ordinal) -or
                $lines[2].Substring(4 + $Kit.Length) -cnotmatch '\A/build/rdp\.[a-zA-Z0-9]{8}/rdp\z' -or
                $lines[3] -cnotmatch '\ACODE [a-f0-9]{32}\z') {
                throw 'Unexpected Linux RDP endpoint.'
            }
            return @{Session=$saved; Fingerprint=$lines[1]; Socket=$lines[2].Substring(4); Code=$lines[3]}
        }
        throw 'Linux desktop response too long.'
    } finally {
        [Array]::Clear($buffer,0,$buffer.Length)
    }
}
if ($CheckOnly) {
    Write-Output 'Checked kit, desktop and local RDP settings. No network access.'
    return
}
if (![Environment]::UserInteractive -or [Console]::IsOutputRedirected -or [Console]::IsInputRedirected) {
    throw 'Run from a private, interactive PowerShell console.'
}
$ssh = Join-Path ([Environment]::SystemDirectory) 'OpenSSH\ssh.exe'
$server = [Diagnostics.Process]::new()
$server.StartInfo.FileName = $ssh
$server.StartInfo.UseShellExecute = $false
$server.StartInfo.RedirectStandardInput = $true
$server.StartInfo.RedirectStandardOutput = $true
$server.StartInfo.Arguments = @(Get-InchikiStartArgs) -join ' '
$started = $false
try {
    $started = $server.Start()
    if (!$started) { throw 'Could not start Windows OpenSSH.' }
    $station = Read-InchikiStart $server.StandardOutput.BaseStream 240000
    if ($server.HasExited) { throw 'Linux desktop is no longer running.' }
    Write-Host ("To reopen, replace -Desktop with -Resume " + $station.Session)
    [Console]::WriteLine($station.Fingerprint)
    [Console]::WriteLine($station.Code)
    $station.Remove('Code')
    if ($CheckTls -or $ManagedTls) { $forward.TlsSha256 = $station.Fingerprint.Substring('TLS SHA-256 '.Length) }
    & $opener @forward -Socket $station.Socket -TraceClient:$TraceClient
} finally {
    try {
        if ($started) {
            $server.StandardInput.Close()
            if (!$server.WaitForExit(15000)) {
                $server.Kill()
                [void]$server.WaitForExit(5000)
                Write-Warning 'SSH shutdown timed out. Check the Linux desktop before restarting.'
            } elseif ($server.ExitCode -ne 0) {
                Write-Warning 'Linux desktop or SSH command exited with an error.'
            }
        }
    } finally { $server.Dispose() }
}

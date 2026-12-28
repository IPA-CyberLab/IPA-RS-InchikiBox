# Observe the unmodified inbox client's public-mode connection to a single-use
# local observer. No dialogs are accepted. No certificates or policies are installed.
[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/workspace.ps1"
$prior = Enter-InchikiWorkspace
$work = $null
try {
    if ($env:GITHUB_ACTIONS -ne 'true' -or $env:GITHUB_EVENT_NAME -ne 'push' -or
        $env:RUNNER_ENVIRONMENT -ne 'github-hosted') {
        throw 'Requires a disposable hosted reference runner'
    }
    if (Get-NetFirewallProfile -PolicyStore ActiveStore | Where-Object Enabled -ne True) {
        throw 'Windows Firewall must be enabled'
    }
    $native = [Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString()
    $client = Join-Path ([Environment]::SystemDirectory) 'mstsc.exe'
    if (!(Test-Path -LiteralPath $client -PathType Leaf)) {
        Write-Host 'mstsc absent on this Windows image, comparison unverified'
        return
    }
    $version = (Get-Item -LiteralPath $client).VersionInfo.FileVersion
    $digest = (Get-FileHash -LiteralPath $client -Algorithm SHA256).Hash
    Write-Host "mstsc host=$native version=$version sha256=$digest"
    $suffix = [Guid]::NewGuid().ToString('N')
    $work = (New-Item -ItemType Directory -Path (Join-Path $env:TEMP "rdp-$suffix")).FullName
    $node = Join-Path $work 'node.exe'
    $license = Join-Path $work 'LICENSE'
    switch ($native) {
        'X64' {
            $arch = 'x64'
            $machine = 0x8664
            $approved = 'ba4e6d110e8c1592a1ecd390f6b05f3da124b13871a5be62b341a07a853c6c32'
        }
        'Arm64' {
            $arch = 'arm64'
            $machine = 0xaa64
            $approved = 'dff59da18b6ffe1bf1ca99e1d2af4906080c481740619f5b5098c0fca28bd9b7'
        }
        default { throw 'No approved comparison interpreter for this architecture' }
    }
    $options = @{ TimeoutSec = 100; MaximumRetryCount = 2; RetryIntervalSec = 2; UseBasicParsing = $true }
    Invoke-WebRequest @options -Uri 'https://raw.githubusercontent.com/nodejs/node/v24.21.0/LICENSE' -OutFile $license
    if ((Get-FileHash -LiteralPath $license -Algorithm SHA256).Hash -ne
        '5888dbb9a1d2b18f2c3e6c5f6af1b39de658372b402a0577b002777f14c62ace') {
        throw 'Node notice mismatch'
    }
    Invoke-WebRequest @options -Uri "https://nodejs.org/dist/v24.21.0/win-$arch/node.exe" -OutFile $node
    if ((Get-FileHash -LiteralPath $node -Algorithm SHA256).Hash -ne $approved) {
        throw 'Node image mismatch'
    }
    $reader = [IO.BinaryReader]::new([IO.File]::OpenRead($node))
    try {
        $reader.BaseStream.Position = 60
        $reader.BaseStream.Position = $reader.ReadUInt32()
        if ($reader.ReadUInt32() -ne 0x4550 -or $reader.ReadUInt16() -ne $machine) {
            throw 'Unexpected PE machine for local test interpreter'
        }
    } finally { $reader.Dispose() }
    if ($env:NODE_OPTIONS -or $env:NODE_PATH) { throw 'Unexpected Node environment' }
    & $node --no-global-search-paths --no-addons --disable-proto=throw --disallow-code-generation-from-strings tests/rdp/observer.cjs --windows $client
    if ($LASTEXITCODE) { throw 'Local RDP observer failed' }
} finally {
    if ($work) { Remove-Item -LiteralPath $work -Recurse -Force }
    Exit-InchikiWorkspace $prior
}

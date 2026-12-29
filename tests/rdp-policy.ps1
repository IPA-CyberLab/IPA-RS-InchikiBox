# Comparison diagnostics only. Read the three policy definitions from
# this disposable runner's installed templates. No user connections,
# names, server lists, publisher lists, certificate stores or writes.
[CmdletBinding()]
param()
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if (!$IsWindows -or $env:GITHUB_ACTIONS -ne 'true' -or $env:GITHUB_EVENT_NAME -ne 'push' -or
    $env:RUNNER_ENVIRONMENT -ne 'github-hosted') { throw 'Hosted reference only' }

function Read-InchikiPolicy([Xml.XmlDocument]$Template, [string]$Name, [string]$Scope) {
    $node = $Template.SelectSingleNode("//*[local-name()='policy' and @name='$Name']")
    if (!$node -or $node.GetAttribute('class') -cne $Scope) { return 'no-template' }
    $key = 'SOFTWARE\Policies\Microsoft\Windows NT\Terminal Services'
    if ($node.GetAttribute('key') -ine $key) { return 'unavailable' }
    $field = $node.GetAttribute('valueName')
    if (!$field) {
        $fields = $node.SelectNodes("./*[local-name()='elements']/*[local-name()='enum' and @valueName]")
        if ($fields.Count -ne 1 -or $fields[0].HasAttribute('key')) { return 'unavailable' }
        $field = $fields[0].GetAttribute('valueName')
    }
    if ($field -notin 'AuthenticationLevel','AllowUnsignedFiles') { return 'unavailable' }
    $hive = if ($Scope -ceq 'User') { [Microsoft.Win32.Registry]::CurrentUser } else {
        [Microsoft.Win32.Registry]::LocalMachine
    }
    $handle = $hive.OpenSubKey($key, $false)
    if (!$handle) { return 'absent' }
    try {
        $value = $handle.GetValue($field, $null, [Microsoft.Win32.RegistryValueOptions]::DoNotExpandEnvironmentNames)
        if ($null -eq $value) { return 'absent' }
        if ($handle.GetValueKind($field) -ne [Microsoft.Win32.RegistryValueKind]::DWord) {
            return 'unavailable'
        }
        if ($value -isnot [int] -or $value -notin 0,1,2) { return 'unavailable' }
        return [string]$value
    } finally { $handle.Dispose() }
}

try {
    $root = [Environment]::GetFolderPath([Environment+SpecialFolder]::Windows)
    $file = Join-Path $root 'PolicyDefinitions\TerminalServer.admx'
    if (([IO.FileInfo]::new($file)).Length -gt 4MB) { throw 'Template size' }
    $settings = [Xml.XmlReaderSettings]::new()
    $settings.MaxCharactersInDocument = 4MB
    $settings.DtdProcessing = [Xml.DtdProcessing]::Prohibit
    $settings.XmlResolver = $null
    $document = [Xml.XmlDocument]::new()
    $document.XmlResolver = $null
    $reader = [Xml.XmlReader]::Create($file, $settings)
    try { $document.Load($reader) } finally { $reader.Dispose() }
    $auth = Read-InchikiPolicy $document TS_SERVER_AUTH Machine
    $user = Read-InchikiPolicy $document TS_CLIENT_ALLOW_UNSIGNED_FILES_1 User
    $device = Read-InchikiPolicy $document TS_CLIENT_ALLOW_UNSIGNED_FILES_2 Machine
    Write-Host "mstsc policy auth=$auth unsigned_user=$user unsigned_device=$device"
} catch { Write-Host 'mstsc policy unavailable' }

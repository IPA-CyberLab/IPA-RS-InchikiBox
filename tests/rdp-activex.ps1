# Windows reference only. Observe the inbox RDP control's numeric events
# with strict server authentication. The parent stops at GCC, before any
# session or credentials. Do not interact with prompts or log free text.
[CmdletBinding()]
param([Parameter(Mandatory = $true)][ValidateRange(1024,65535)][int]$Port)
Set-StrictMode -Version 3.0
$ErrorActionPreference = 'Stop'
$stage = 'guard'
$form = $null
try {
    if ($env:GITHUB_ACTIONS -cne 'true' -or $env:GITHUB_EVENT_NAME -cne 'push' -or
        $env:RUNNER_ENVIRONMENT -cne 'github-hosted' -or $PSVersionTable.PSEdition -ne 'Desktop' -or
        [Threading.Thread]::CurrentThread.GetApartmentState() -ne 'STA') {
        throw 'Requires a disposable hosted reference runner'
    }
    # Enter-InchikiWorkspace was called by the PowerShell 7 parent.
    $root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
    foreach ($part in 'build','tmp') {
        $root = Join-Path $root $part
        if ([IO.File]::GetAttributes($root) -band [IO.FileAttributes]::ReparsePoint) {
            throw 'Reparse point'
        }
    }
    foreach ($path in @($env:TEMP,$env:TMP,$env:TMPDIR,([IO.Path]::GetTempPath()))) {
        if ($path.TrimEnd('\') -ine $root) { throw 'Unexpected workspace' }
    }
    $stage = 'compile'
    Add-Type -AssemblyName System.Windows.Forms
    Add-Type -ReferencedAssemblies 'System.dll','System.Windows.Forms.dll','System.Drawing.dll' -TypeDefinition @'
using System;
using System.Windows.Forms;
using System.Runtime.InteropServices;
using System.Runtime.InteropServices.ComTypes;

public sealed class TrialHost : AxHost {
    // Only the two leading IDispatch methods are needed. Ask the installed
    // type library for the event DISPIDs. No imported interop assembly.
    [ComImport, Guid("00020400-0000-0000-C000-000000000046"),
     InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    private interface DispatchInfo {
        void GetTypeInfoCount(out uint available);
        void GetTypeInfo(uint index, uint locale, out ITypeInfo info);
    }
    private Guid events = new Guid("336d5562-efa8-482e-8cb3-c5c0fc7a7db6");
    private ITypeInfo description;
    public bool Connecting, Established, Displayed, Dismissed;
    public int? Warning, Logon;
    public void ResetObservation() {
        Connecting = Established = Displayed = Dismissed = false;
        Reason = Fatal = -1;
        Warning = Logon = null;
    }
    public int Reason = -1, Fatal = -1;
    public TrialHost() : base("C0EFA91A-EEB7-41C7-97FA-F0ED645EFB24") {}
    private void Watch(string name, Delegate callback) {
        int[] ids = new int[1];
        description.GetIDsOfNames(new string[] { name }, 1, ids);
        if (ids[0] < 0) throw new InvalidOperationException();
        ComEventsHelper.Combine(GetOcx(), events, ids[0], callback);
    }
    public void Observe() {
        ITypeInfo client;
        ((DispatchInfo)GetOcx()).GetTypeInfo(0, 0, out client);
        ITypeLib library;
        int index;
        client.GetContainingTypeLib(out library, out index);
        library.GetTypeInfoOfGuid(ref events, out description);
        Watch("OnConnecting", new Action(() => Connecting = true));
        Watch("OnConnected", new Action(() => Established = true));
        Watch("OnDisconnected", new Action<int>(n => Reason = n));
        Watch("OnFatalError", new Action<int>(n => Fatal = n));
        Watch("OnWarning", new Action<int>(n => Warning = n));
        Watch("OnLogonError", new Action<int>(n => Logon = n));
        Watch("OnAuthenticationWarningDisplayed", new Action(() => Displayed = true));
        Watch("OnAuthenticationWarningDismissed", new Action(() => Dismissed = true));
    }
}
'@
    $stage = 'control'
    $form = [System.Windows.Forms.Form]::new()
    $form.ShowInTaskbar = $false
    $panel = [TrialHost]::new()
    $panel.Dock = 'Fill'
    $form.Controls.Add($panel)
    $form.Show()
    $stage = 'events'
    $panel.Observe()
    $stage = 'settings'
    $client = $panel.GetOcx()
    $client.Server = '127.0.0.1'
    $client.DesktopWidth = 1024
    $client.DesktopHeight = 432
    $settings = $client.AdvancedSettings7
    $settings.RDPPort = $Port
    $settings.EnableAutoReconnect = $false
    $settings.RedirectDrives = $false
    $settings.RedirectPrinters = $false
    $settings.RedirectSmartCards = $false
    $settings.RedirectClipboard = $false
    $settings.EnableCredSspSupport = $true
    $settings.AuthenticationLevel = 1
    $stage = 'verify'
    if ($client.Server -cne '127.0.0.1' -or $settings.RDPPort -ne $Port -or
        $settings.AuthenticationLevel -ne 1 -or !$settings.EnableCredSspSupport -or
        $settings.EnableAutoReconnect -or $settings.RedirectDrives -or $settings.RedirectPrinters -or
        $settings.RedirectSmartCards -or $settings.RedirectClipboard) { throw 'Test conditions' }
    # Keep a disconnect from control initialization separate from this trial.
    [System.Windows.Forms.Application]::DoEvents()
    $before = [int]$client.Connected
    $prior = $panel.Reason
    if ($before -ne 0) { throw 'Unexpected state' }
    $panel.ResetObservation()
    $stage = 'connect'
    $timer = [Diagnostics.Stopwatch]::StartNew()
    [void]$client.Connect()
    $immediate = [int]$client.Connected
    $stage = 'observe'
    while ($panel.Reason -eq -1 -and $panel.Fatal -eq -1 -and $timer.ElapsedMilliseconds -lt 8500) {
        [System.Windows.Forms.Application]::DoEvents()
        [Threading.Thread]::Sleep(15)
    }
    $stage = 'result'
    $extended = [int]$client.ExtendedDisconnectReason
    $line = "connecting=$([int]$panel.Connecting) connected=$([int]$panel.Established)"
    $line += " reason=$($panel.Reason) extended=$extended fatal=$($panel.Fatal)"
    $warning = if ($null -eq $panel.Warning) { 'none' } else { [int]$panel.Warning }
    $logon = if ($null -eq $panel.Logon) { 'none' } else { [int]$panel.Logon }
    $line += " prior=$prior state=$before,$immediate,$([int]$client.Connected)"
    $line += " warning=$warning logon=$logon displayed=$([int]$panel.Displayed) dismissed=$([int]$panel.Dismissed)"
    [Console]::Out.WriteLine($line)
} catch {
    $code = [int]$_.Exception.GetBaseException().HResult
    [Console]::Out.WriteLine("unavailable=$stage hresult=$code")
    exit 2
} finally {
    if ($null -ne $form) { $form.Dispose() }
}

using System;
using System.IO;
using System.Runtime.InteropServices;

// System32 on the Windows comparison host only. Never derive a destination
// from a cabinet name. Process exactly one pinned member per pass.
[assembly: DefaultDllImportSearchPaths(DllImportSearchPath.System32)]
public static class InchikiCabinetCheck {
    [UnmanagedFunctionPointer(CallingConvention.Winapi)]
    private delegate uint Notify(IntPtr cookie, uint code, IntPtr info, IntPtr aux);
    [DllImport("setupapi.dll", ExactSpelling = true, CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern bool SetupIterateCabinetW(string path, uint reserved,
                                                   Notify callback, IntPtr context);
    // Layout of the scalar fields preceding FILE_IN_CABINET_INFO_W.FullTargetName.
    // The destination field contains 260 UTF-16 code units, including its NUL.
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    private struct FileInfoW {
        internal IntPtr Name;
        internal uint Size, Error;
        internal ushort Date, Time, Attributes;
        internal ushort FirstTargetUnit;
    }
    public static void Extract(string path, string member, uint length, string target) {
        if (!Path.IsPathFullyQualified(path) || !Path.IsPathFullyQualified(target) ||
            !String.Equals(Path.GetDirectoryName(path), Path.GetDirectoryName(target),
                           StringComparison.OrdinalIgnoreCase) ||
            target.Length >= 260 || File.Exists(target) || Directory.Exists(target) ||
            length == 0 || length > 32 * 1024 * 1024 ||
            (member != "ClientGUIx64" && member != "Service" && member != "ClientCmd"))
            throw new ArgumentException("Unexpected comparison inputs");
        int offset = Marshal.OffsetOf<FileInfoW>(nameof(FileInfoW.FirstTargetUnit)).ToInt32();
        bool selected = false, written = false, failed = false;
        int count = 0;
        Notify select = (cookie, code, info, extra) => {
            try {
                if (!failed && code == 0x10) return 0; // CABINETINFO
                if (!failed && code == 0x11 && ++count <= 64 && info != IntPtr.Zero) {
                    FileInfoW entry = Marshal.PtrToStructure<FileInfoW>(info);
                    if (Marshal.PtrToStringUni(entry.Name) != member) return 2; // skip
                    if (!selected && entry.Size == length) {
                        selected = true;
                        Marshal.Copy((target + '\0').ToCharArray(), 0,
                                     IntPtr.Add(info, offset), target.Length + 1);
                        return 1; // extract only this member
                    }
                }
                if (!failed && code == 0x13 && selected && !written && info != IntPtr.Zero &&
                    Marshal.ReadInt32(info, 2 * IntPtr.Size) == 0 &&
                    String.Equals(Marshal.PtrToStringUni(Marshal.ReadIntPtr(info)), target,
                                  StringComparison.OrdinalIgnoreCase)) {
                    written = true;
                    return 0;
                }
            } catch (Exception) { /* Report errors only after the native call. */ }
            failed = true;
            return code == 0x11 ? 0u : 13u;
        };
        bool ok = SetupIterateCabinetW(path, 0, select, IntPtr.Zero);
        if (!ok || failed || !written || !selected)
            throw new InvalidOperationException("Cabinet comparison error " +
                Marshal.GetLastWin32Error() + " entries=" + count + " selected=" + selected);
    }
}

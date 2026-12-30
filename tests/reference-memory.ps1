# Loaded only by the process observing a guest on the comparison machine.
# A completed child's PID may no longer be usable for a .NET process-list
# lookup. Preserve the handle returned for that particular launch.
if ($null -eq ('Inchiki.ReferenceMemory' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;
namespace Inchiki {
    public static class ReferenceMemory {
        [StructLayout(LayoutKind.Sequential)]
        public struct Counters {
            public uint Size, PageFaults;
            public UIntPtr PeakWorkingSet, WorkingSet;
            public UIntPtr PeakPaged, Paged, PeakNonPaged, NonPaged;
            public UIntPtr Pagefile, PeakPagefile;
        }
        [DefaultDllImportSearchPaths(DllImportSearchPath.System32)]
        [DllImport("kernel32.dll", ExactSpelling = true, SetLastError = true)]
        [return: MarshalAs(UnmanagedType.Bool)]
        private static extern bool K32GetProcessMemoryInfo(
            SafeProcessHandle process, out Counters counters, uint bytes);
        public static ulong Read(SafeProcessHandle process) {
            uint bytes = (uint)Marshal.SizeOf<Counters>();
            if (bytes != 72 || IntPtr.Size != 8)
                throw new InvalidOperationException("Expected Win64 process counters");
            Counters counters;
            if (!K32GetProcessMemoryInfo(process, out counters, bytes))
                throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error());
            return counters.PeakWorkingSet.ToUInt64();
        }
    }
}
'@
}

using System;
using System.Runtime.InteropServices;

// Windows reference only. Call system MSI directly, never an installation
// session or a loader. Deliberately vary chunk sizes from the guest reader.
[assembly: DefaultDllImportSearchPaths(DllImportSearchPath.System32)]
public static class InchikiReadOnlyMsi {
    const string Msi = "msi.dll";
    [DllImport(Msi, ExactSpelling=true, CharSet=CharSet.Unicode)]
    static extern uint MsiOpenDatabaseW(string path, IntPtr mode, out uint database);
    [DllImport(Msi, ExactSpelling=true, CharSet=CharSet.Unicode)]
    static extern uint MsiDatabaseOpenViewW(uint db, string query, out uint view);
    [DllImport(Msi, ExactSpelling=true)]
    static extern uint MsiCreateRecord(uint fields);
    [DllImport(Msi, ExactSpelling=true, CharSet=CharSet.Unicode)]
    static extern uint MsiRecordSetStringW(uint record, uint field, string value);
    [DllImport(Msi, ExactSpelling=true)]
    static extern uint MsiViewExecute(uint view, uint record);
    [DllImport(Msi, ExactSpelling=true)]
    static extern uint MsiViewFetch(uint view, out uint record);
    [DllImport(Msi, ExactSpelling=true)]
    static extern uint MsiRecordReadStream(uint record, uint field, [Out] byte[] bytes, ref uint count);
    [DllImport(Msi, ExactSpelling=true)]
    static extern uint MsiCloseHandle(uint handle);

    static void Require(uint result, string operation) {
        if (result != 0) throw new InvalidOperationException(operation + " code=" + result);
    }
    public static byte[] Read(string path, string key, int length) {
        if (length <= 0 || length > 4 * 1024 * 1024) throw new ArgumentOutOfRangeException("length");
        return Stream(path, key, length, "Binary");
    }
    public static byte[] ReadCabinet(string path, int length) {
        if (length != 36998936 && length != 43871696) throw new ArgumentOutOfRangeException("length");
        return Stream(path, "cab1.cab", length, "_Streams");
    }
    static byte[] Stream(string path, string key, int length, string table) {
        uint db = 0, view = 0, arg = 0, row = 0, extra = 0;
        try {
            Require(MsiOpenDatabaseW(path, IntPtr.Zero, out db), "database");
            Require(MsiDatabaseOpenViewW(db,
                "SELECT `Data` FROM `" + table + "` WHERE `Name` = ?", out view), "query");
            arg = MsiCreateRecord(1);
            if (arg == 0) throw new InvalidOperationException("parameter record");
            Require(MsiRecordSetStringW(arg, 1, key), "parameter");
            Require(MsiViewExecute(view, arg), "execute");
            Require(MsiViewFetch(view, out row), "fetch");
            if (MsiViewFetch(view, out extra) != 259)
                throw new InvalidOperationException("MSI stream key not unique");
            byte[] bytes = new byte[length];
            byte[] chunk = new byte[32749];
            int used = 0;
            for (;;) {
                uint n = (uint)chunk.Length;
                Require(MsiRecordReadStream(row, 1, chunk, ref n), "stream");
                if (n == 0) break;
                if (n > chunk.Length || n > length - used)
                    throw new InvalidOperationException("MSI stream bounds");
                Buffer.BlockCopy(chunk, 0, bytes, used, (int)n);
                used += (int)n;
            }
            if (used != length) throw new InvalidOperationException("MSI stream size");
            return bytes;
        } finally {
            foreach (uint h in new uint[]{extra, row, arg, view, db}) if (h != 0) MsiCloseHandle(h);
        }
    }
}

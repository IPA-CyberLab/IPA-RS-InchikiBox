#pragma once
// Shared by the worker's PE loader and the broker's independent
// service approval path. The normal PE limit is lower.
enum { FullExeLimit = 20 * 1024 * 1024, LargeExeLimit = 26 * 1024 * 1024 };
// One opt-in, non-writable range. The resident slot stays at 26 MiB.
enum {
    PagedExeLimit = 32 * 1024 * 1024,
    WindowPrefix = 65536,
    WindowBase = 512 * 1024,
    WindowSize = 8 * 1024 * 1024
};
enum { LibraryLimit = 4, ClientLimit = 4 };
enum {
    Custom,
    Kernel32,
    User32,
    Gdi32,
    Imm32,
    Advapi32,
    Ntdll,
    NtKernel,
    KernelBase,
    FileVersion,
    Msimg32,
    Shell32,
    Ole32,
    Shlwapi,
    Ws2,
    Iphlpapi,
    Dnsapi,
    Winhttp,
    Ibservice,
    Msi,
    OleAut,
    Netapi32,
    ActiveDs,
    Msvcrt,
    Bcrypt,
    BcryptPrimitives,
    Comctl32,
    Secur32,
    Ucrt,
    Comdlg32,
    Normaliz,
    CfgMgr32,
    SetupApi,
    WtsApi32,
    ComBase,
    SystemLimit
};

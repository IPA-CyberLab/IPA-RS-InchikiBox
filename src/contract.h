// The contract decides which guest module to load, not which host file to
// open. Keep the version as part of the key. The optional suffix is matched
// separately so an unrecognized revision cannot select a nearby one.
static const struct {
    const char *name;
    unsigned host;
} contracts[] = {
    {"api-ms-win-crt-convert-l1-1-0", Ucrt},
    {"api-ms-win-crt-environment-l1-1-0", Ucrt},
    {"api-ms-win-crt-filesystem-l1-1-0", Ucrt},
    {"api-ms-win-crt-heap-l1-1-0", Ucrt},
    {"api-ms-win-crt-stdio-l1-1-0", Ucrt},
    {"api-ms-win-crt-string-l1-1-0", Ucrt},
    {"api-ms-win-crt-runtime-l1-1-0", Ucrt},
    {"api-ms-win-crt-utility-l1-1-0", Ucrt},
    {"api-ms-win-crt-time-l1-1-0", Ucrt},
    {"api-ms-win-crt-locale-l1-1-0", Ucrt},
    {"api-ms-win-crt-math-l1-1-0", Ucrt},
    {"api-ms-win-crt-multibyte-l1-1-0", Ucrt},
    {"api-ms-win-core-winrt-string-l1-1-0", ComBase},
    {"api-ms-win-core-winrt-l1-1-0", ComBase},
    {"api-ms-win-core-processenvironment-l1-1-0", KernelBase},
    {"api-ms-win-core-file-l1-1-0", KernelBase},
    {"api-ms-win-core-path-l1-1-0", KernelBase},
    {"api-ms-win-core-processthreads-l1-1-0", Kernel32},
    {"api-ms-win-core-errorhandling-l1-1-0", KernelBase},
    {"api-ms-win-core-string-l1-1-0", KernelBase},
    {"api-ms-win-core-profile-l1-1-0", KernelBase},
    {"api-ms-win-core-synch-l1-1-0", KernelBase},
    {"api-ms-win-core-synch-l1-2-0", KernelBase},
    {"api-ms-win-core-handle-l1-1-0", KernelBase},
    {"api-ms-win-core-heap-l1-1-0", KernelBase},
    {"api-ms-win-core-sysinfo-l1-1-0", KernelBase},
    {"api-ms-win-core-timezone-l1-1-0", KernelBase},
    {"api-ms-win-core-libraryloader-l1-2-0", KernelBase},
};
static unsigned contract_lower(unsigned c) {
    return c >= 'A' && c <= 'Z' ? c + 'a' - 'A' : c;
}
static int contract_prefix(unsigned a, unsigned b, unsigned c, unsigned d) {
    if (d != '-')
        return 0;
    a = contract_lower(a);
    b = contract_lower(b);
    c = contract_lower(c);
    return (a == 'a' && b == 'p' && c == 'i') || (a == 'e' && b == 'x' && c == 't');
}
static int contract_owner(const char *name) {
    for (unsigned i = 0; i < sizeof contracts / sizeof *contracts; ++i) {
        const char *p = contracts[i].name;
        unsigned j = 0;
        while (p[j] && contract_lower((u8)name[j]) == (u8)p[j])
            ++j;
        if (!p[j] && (!name[j] || (name[j] == '.' && contract_lower((u8)name[j + 1]) == 'd' &&
                                   contract_lower((u8)name[j + 2]) == 'l' &&
                                   contract_lower((u8)name[j + 3]) == 'l' && !name[j + 4])))
            return contracts[i].host;
    }
    return -1;
}
// One implementation can have entry points in two guest module images.
// Only explicitly selected, implemented functions are also exposed through
// the new host. No guest address or name is ever a host function pointer.
static int module_exports(unsigned module, unsigned id) {
    if (services[id].module == module)
        return 1;
    // Share stateless implementations, never a FILE object, heap
    // allocation identity, or errno storage across runtime DLLs.
    if (module == Ucrt && services[id].module == Msvcrt) {
        if (services[id].group == ByteStringCall)
            return 1;
        switch (id) {
        case Apimemcpy:
        case Apimemmove:
        case Apimemset:
        case Api_initterm:
        case Api_initterm_e:
        case Api_resetstkoflw:
        case Apiabort:
            return 1;
        }
    }
    if (services[id].module == Normaliz && (module == Kernel32 || module == KernelBase))
        return id == ApiNormalizeString || id == ApiIsNormalizedString;
    // The Win64 unwind entry points are present in both named DLLs.
    if (module == Ntdll)
        return id == ApiRtlCaptureContext || id == ApiRtlLookupFunctionEntry ||
               id == ApiRtlVirtualUnwind || id == ApiRtlUnwindEx || id == ApiRtlUnwind;
    if (module != KernelBase || services[id].module != Kernel32)
        return 0;
    switch (id) {
    case ApiGetStdHandle:
    case ApiGetCommandLineW:
    case ApiGetEnvironmentVariableW:
    case ApiSetEnvironmentVariableW:
    case ApiGetEnvironmentStringsW:
    case ApiFreeEnvironmentStringsW:
    case ApiReadFile:
    case ApiWriteFile:
    case ApiReadFileEx:
    case ApiWriteFileEx:
    case ApiLockFile:
    case ApiUnlockFile:
    case ApiLockFileEx:
    case ApiUnlockFileEx:
    case ApiGetFileSizeEx:
    case ApiGetFileType:
    case ApiSetFilePointer:
    case ApiGetShortPathNameW:
    case ApiGetShortPathNameA:
    case ApiSetFilePointerEx:
    case ApiSetEndOfFile:
    case ApiDeleteFileW:
    case ApiGetCurrentProcess:
    case ApiGetCurrentThread:
    case ApiSetThreadStackGuarantee:
    case ApiGetCurrentProcessId:
    case ApiGetCurrentThreadId:
    case ApiOpenThread:
    case ApiGetThreadId:
    case ApiGetThreadTimes:
    case ApiGetThreadDescription:
    case ApiSetThreadDescription:
    case ApiExitProcess:
    case ApiExitThread:
    case ApiGetExitCodeProcess:
    case ApiGetLastError:
    case ApiSetLastError:
    case ApiMultiByteToWideChar:
    case ApiWideCharToMultiByte:
    case ApiQueryPerformanceCounter:
    case ApiQueryPerformanceFrequency:
    case ApiCloseHandle:
    case ApiDuplicateHandle:
    case ApiCreateEventW:
    case ApiSetEvent:
    case ApiResetEvent:
    case ApiPulseEvent:
    case ApiWaitForSingleObject:
    case ApiCreateMutexW:
    case ApiReleaseMutex:
    case ApiInitializeCriticalSectionEx:
    case ApiSleep:
    case ApiSleepEx:
    case ApiGetProcessHeap:
    case ApiHeapAlloc:
    case ApiHeapFree:
    case ApiHeapReAlloc:
    case ApiHeapSize:
    case ApiGetSystemTime:
    case ApiGetSystemInfo:
    case ApiGetLocalTime:
    case ApiGetTickCount64:
    case ApiGetSystemTimeAsFileTime:
    case ApiGetSystemTimePreciseAsFileTime:
    case ApiGetCurrentThreadStackLimits:
    case ApiGetCurrentProcessorNumberEx:
    case ApiFileTimeToSystemTime:
    case ApiSystemTimeToFileTime:
    case ApiGetTimeZoneInformation:
    case ApiGetTimeZoneInformationForYear:
    case ApiGetDynamicTimeZoneInformation:
    case ApiSystemTimeToTzSpecificLocalTime:
    case ApiTzSpecificLocalTimeToSystemTime:
    case ApiSystemTimeToTzSpecificLocalTimeEx:
    case ApiTzSpecificLocalTimeToSystemTimeEx:
    case ApiGetProcAddress:
    case ApiGetModuleFileNameW:
    case ApiFreeLibrary:
        return 1;
    }
    return 0;
}

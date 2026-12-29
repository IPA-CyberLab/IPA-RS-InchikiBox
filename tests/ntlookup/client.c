// Only test the availability of named exports of loaded system DLLs.
// Never enumerate memory, print addresses or invoke a resolved routine.
#include "../msipkg/output.h"
API Q GetModuleHandleW(const W *);
API Q GetProcAddress(Q, const char *);
API D GetLastError(void);
static const char *const names[] = {
    "RtlCaptureContext",
    "RtlLookupFunctionEntry",
    "RtlVirtualUnwind",
    "RtlUnwindEx",
    "RtlUnwind",
    "RtlRestoreContext",
    "RtlAddFunctionTable",
    "RtlDeleteFunctionTable",
    "NtCreateWaitCompletionPacket",
    "NtAssociateWaitCompletionPacket",
    "NtCancelWaitCompletionPacket",
    "NtRemoveIoCompletion",
    "NtQueryPerformanceCounter",
    "RtlQueryPerformanceCounter",
    "RtlQueryPerformanceFrequency",
    "NtSetTimerResolution",
    "NtQueryTimerResolution",
    "NtQuerySystemInformation",
    "NtQueryInformationThread",
    "RtlGetVersion",
    "RtlWaitOnAddress",
    "RtlWakeAddressSingle",
    "RtlWakeAddressAll",
    "RtlGetCurrentPeb",
    "RtlGetCurrentProcessorNumber",
    "RtlGetCurrentProcessorNumberEx",
    "RtlAddVectoredExceptionHandler",
    "RtlAddVectoredContinueHandler",
    "RtlRemoveVectoredExceptionHandler",
    "RtlRemoveVectoredContinueHandler",
    "RtlSetUnhandledExceptionFilter",
    "RtlGetNtVersionNumbers",
    "SetThreadStackGuarantee",
    "SetThreadDescription",
    "GetCurrentThreadStackLimits",
    "GetSystemTimePreciseAsFileTime",
    "GetSystemTimeAdjustmentPrecise",
    "GetProcessDefaultCpuSets",
    "GetSystemCpuSetInformation",
    "GetCurrentProcessorNumberEx",
};
static void query(const W *name) {
    Q lib = GetModuleHandleW(name);
    CHECK(lib, 11);
    D span = sizeof names / sizeof names[0];
    number(span);
    append("/");
    for (D i = 0; i < span; ++i) {
        Q target = GetProcAddress(lib, names[i]);
        CHECK(target || GetLastError() == 127, 12);
        append(target ? "1" : "0");
    }
}
void start(void) {
    append("nt=");
    query(L"ntdll.dll");
    append(" kernel=");
    query(L"kernel32.dll");
    append(" base=");
    query(L"kernelbase.dll");
    finish(0);
}

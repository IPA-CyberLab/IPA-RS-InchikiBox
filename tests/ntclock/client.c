// Compare two API families within the same process and epoch. Do not
// record absolute time, host processor count, or any virtual addresses.
#include "../msipkg/output.h"
API Q GetModuleHandleW(const W *);
API Q GetProcAddress(Q, const char *);
API int QueryPerformanceCounter(Q *);
API int QueryPerformanceFrequency(Q *);
API D GetLastError(void);
API void SetLastError(D);
API void Sleep(D);
typedef D (*NtQuery)(Q *, Q *);
typedef B (*RtlQuery)(Q *);
typedef D (*Current)(void);
typedef struct {
    W group;
    B number, spare;
} Processor;
typedef void (*CurrentEx)(Processor *);
API D GetActiveProcessorCount(W);
void start(void) {
    Q nt = GetModuleHandleW(L"ntdll.dll");
    CHECK(nt, 1);
    NtQuery query = (NtQuery)GetProcAddress(nt, "NtQueryPerformanceCounter");
    RtlQuery count = (RtlQuery)GetProcAddress(nt, "RtlQueryPerformanceCounter");
    RtlQuery freq = (RtlQuery)GetProcAddress(nt, "RtlQueryPerformanceFrequency");
    Current cpu = (Current)GetProcAddress(nt, "RtlGetCurrentProcessorNumber");
    CurrentEx ex = (CurrentEx)GetProcAddress(nt, "RtlGetCurrentProcessorNumberEx");
    CHECK(query && count && freq && cpu && ex, 2);
    Q hz = 0, fhz = 0, rhz = 0, start, a, b, c, stop;
    CHECK(QueryPerformanceFrequency(&hz) && hz && QueryPerformanceCounter(&start), 3);
    SetLastError(0x1234);
    CHECK(!query(&a, &fhz) && fhz == hz && GetLastError() == 0x1234, 4);
    CHECK(freq(&rhz) && rhz == hz && count(&b), 5);
    CHECK(!query(&c, 0) && GetLastError() == 0x1234, 6);
    Sleep(4);
    CHECK(QueryPerformanceCounter(&stop) && start <= a && a <= b && b <= c && c < stop, 7);
    Processor p = {0xffff, 0xff, 0};
    ex(&p);
    CHECK(cpu() < GetActiveProcessorCount(0xffff), 8);
    CHECK(p.group != 0xffff && p.number < GetActiveProcessorCount(p.group), 9);
    append("frequency=1 monotonic=1 optional=1 preserved=1 cpu=1");
    finish(0);
}

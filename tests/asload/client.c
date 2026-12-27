#include "api.h"
#define PROBE(n, s) probe(L"api-ms-win-core-" n L".dll", #s)
void start(void) {
    PROBE(L"processenvironment-l1-1-0", GetStdHandle);
    PROBE(L"file-l1-1-0", ReadFile);
    PROBE(L"processthreads-l1-1-0", GetCurrentProcessId);
    PROBE(L"errorhandling-l1-1-0", GetLastError);
    PROBE(L"string-l1-1-0", MultiByteToWideChar);
    PROBE(L"profile-l1-1-0", QueryPerformanceFrequency);
    PROBE(L"synch-l1-1-0", WaitForSingleObject);
    PROBE(L"synch-l1-2-0", WaitOnAddress);
    PROBE(L"handle-l1-1-0", CloseHandle);
    PROBE(L"heap-l1-1-0", HeapAlloc);
    PROBE(L"sysinfo-l1-1-0", GetTickCount64);
    PROBE(L"timezone-l1-1-0", GetTimeZoneInformation);
    PROBE(L"libraryloader-l1-2-0", GetProcAddress);
    done();
}

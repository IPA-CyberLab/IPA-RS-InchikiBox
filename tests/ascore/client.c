// No classic import descriptor. All dependencies are named contracts.
#include "../tzseason/api.h"
API U GetCurrentThreadId(void);
API U GetCurrentProcessId(void);
API H GetProcessHeap(void);
API H HeapAlloc(H, U, Word);
API int HeapFree(H, U, H);
API H CreateEventW(H, int, int, const W *);
API U WaitForSingleObject(H, U);
API int SetEvent(H);
API int QueryPerformanceFrequency(Word *);
API int QueryPerformanceCounter(Word *);
API Word GetTickCount64(void);
API int MultiByteToWideChar(U, U, const char *, int, W *, int);
API int WideCharToMultiByte(U, U, const W *, int, char *, int, const char *, int *);
static const Zone tip = {.bias = -540};
static const Date first = {2019, 4, 6, 30, 15, 0, 0, 57};
void start(void) {
    SetLastError(MARK);
    note(GetLastError());
    note(GetCurrentThreadId() != 0);
    note(GetCurrentProcessId() != 0);
    H event = CreateEventW(0, 0, 0, 0);
    CHECK(event, 11);
    note(WaitForSingleObject(event, 0));
    note(SetEvent(event));
    note(WaitForSingleObject(event, 0));
    note(WaitForSingleObject(event, 0));
    note(CloseHandle(event));
    Word count, after, freq, then = GetTickCount64();
    CHECK(QueryPerformanceFrequency(&freq), 12);
    CHECK(QueryPerformanceCounter(&count), 13);
    H heap = GetProcessHeap();
    W *text = HeapAlloc(heap, 8, 32);
    CHECK(text, 14);
    note(text[0] == 0 && text[15] == 0);
    static const char input[] = "\x93\xfa\x96\x7b";
    char result[12];
    note(MultiByteToWideChar(932, 0, input, -1, text, 16));
    note(text[0]);
    note(text[1]);
    CHECK(WideCharToMultiByte(932, 0, text, -1, result, 12, 0, 0) == sizeof input, 15);
    for (unsigned i = 0; i < sizeof input; i++)
        note((unsigned char)result[i]);
    note(HeapFree(heap, 0, text));
    Date local = {0};
    int ok = SystemTimeToTzSpecificLocalTime(&tip, &first, &local);
    record(ok, &local);
    CHECK(QueryPerformanceCounter(&after), 16);
    note(after >= count && freq != 0);
    note(GetTickCount64() >= then);
    done();
}

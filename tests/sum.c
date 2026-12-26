// Windows LLP64. Synchronous anonymous pipes only.
typedef unsigned long DWORD;
typedef void *HANDLE;
__declspec(dllimport) HANDLE GetStdHandle(DWORD);
__declspec(dllimport) int ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
__declspec(dllimport) int WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
__declspec(dllimport) __declspec(noreturn) void ExitProcess(DWORD);

#ifndef INPUT_CHUNK
#define INPUT_CHUNK 16
#endif
void start(void) {
    unsigned char buf[INPUT_CHUNK];
    char digits[10];
    HANDLE input = GetStdHandle(-10);
    DWORD n, sum = 0, total = 0;
    // A closed anonymous pipe can signal ERROR_BROKEN_PIPE.
    while (ReadFile(input, buf, sizeof buf, &n, 0) && n) {
        total += n;
        if (total > 128) ExitProcess(252);
        for (DWORD i = 0; i < n; ++i) sum += buf[i];
    }
    if (!total) ExitProcess(252);
    DWORD pos = sizeof digits, x = sum;
    do {
        digits[--pos] = '0' + x % 10;
        x /= 10;
    } while (x);
    HANDLE output = GetStdHandle(-11);
    while (pos < sizeof digits) {
        if (!WriteFile(output, digits + pos, sizeof digits - pos, &n, 0) || !n)
            ExitProcess(253);
        pos += n;
    }
    ExitProcess(sum % 251);
}

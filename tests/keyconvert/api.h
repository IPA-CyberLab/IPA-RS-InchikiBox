// The tests only use the current virtual layout and caller-supplied state.
#include "../editor/windows.h"
typedef unsigned char B;
typedef U D;
typedef H Q;
API H GetKeyboardLayout(U);
API int GetKeyboardLayoutList(int, H *);
API int GetKeyboardLayoutNameA(char *);
API int GetKeyboardLayoutNameW(W *);
API int GetKeyboardType(int);
API U GetCurrentThreadId(void);
API U MapVirtualKeyExA(U, U, H);
API U MapVirtualKeyExW(U, U, H);
API short VkKeyScanW(W);
API short VkKeyScanA(char);
API short VkKeyScanExW(W, H);
API short VkKeyScanExA(char, H);
API int ToUnicode(U, U, const B *, W *, int, U);
API int ToUnicodeEx(U, U, const B *, W *, int, U, H);
API int ToAscii(U, U, const B *, W *, U);
API int ToAsciiEx(U, U, const B *, W *, U, H);
API int PeekMessageW(Message *, H, U, U, U);
API int GetKeyboardState(B *);
API int SetKeyboardState(const B *);
API U GetLastError(void);
API void SetLastError(U);
#define CHECK(s, n)                                                                                \
    do {                                                                                           \
        if (!(s))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
#include "../msipkg/report.h"
static void field(U v) {
    if (pos)
        append(",");
    number(v);
}

// Keep DLL ownership and arity next to each import. Never dispatch a symbol
// just by its name if it was requested from the wrong library.
enum { Custom, Kernel32, User32, Gdi32 };
#define SERVICES(X)                                                                                \
    X(GetStdHandle, Kernel32, 1)                                                                   \
    X(ReadFile, Kernel32, 5) X(WriteFile, Kernel32, 5) X(ExitProcess, Kernel32, 1)                 \
        X(CloseHandle, Kernel32, 1) X(GetLastError, Kernel32, 0) X(SetLastError, Kernel32, 1)      \
            X(CreateFileW, Kernel32, 7) X(CreateEventW, Kernel32, 4) X(SetEvent, Kernel32, 1)      \
                X(ResetEvent, Kernel32, 1) X(WaitForSingleObject, Kernel32, 2) X(                  \
                    MultiByteToWideChar, Kernel32, 6) X(WideCharToMultiByte, Kernel32, 8)          \
                    X(GetACP, Kernel32, 0) X(GetUserDefaultUILanguage, Kernel32, 0) X(             \
                        GetSystemDefaultLangID, Kernel32, 0) X(GetUserDefaultLCID, Kernel32, 0)    \
                        X(GetUserDefaultLocaleName, Kernel32, 2) X(GetModuleHandleW, Kernel32, 1)  \
                            X(TlsAlloc, Kernel32, 0) X(TlsSetValue, Kernel32, 2)                   \
                                X(TlsGetValue, Kernel32, 1) X(TlsFree, Kernel32, 1) X(             \
                                    RegisterClassW, User32, 1) X(CreateWindowExW, User32, 12)      \
                                    X(DefWindowProcW, User32, 4) X(DestroyWindow, User32, 1) X(    \
                                        PostQuitMessage, User32, 1) X(GetMessageW, User32, 4)      \
                                        X(DispatchMessageW, User32, 1) X(ShowWindow, User32, 2)    \
                                            X(PostMessageW, User32, 4) X(GetDC, User32, 1)         \
                                                X(ReleaseDC, User32, 2)                            \
                                                    X(GetClientRect, User32, 2)                    \
                                                        X(FillRect, User32, 3)                     \
                                                            X(GetWindowTextW, User32, 3)           \
                                                                X(CreateSolidBrush, Gdi32, 1)      \
                                                                    X(DeleteObject, Gdi32, 1)      \
                                                                        X(GetPixel, Gdi32, 3)
#define ENUM_SERVICE(name, module, count) Api##name,
enum { SERVICES(ENUM_SERVICE) ApiCount };
#define DESCRIBE(name, module, count) {#name, module, count},
static const struct {
    const char *name;
    unsigned module, arity;
} services[] = {SERVICES(DESCRIBE)};
#undef DESCRIBE
#undef ENUM_SERVICE
#undef SERVICES
_Static_assert(ApiCount <= 64, "IAT binding bitset");

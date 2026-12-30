typedef void *Handle;
typedef unsigned long D;
typedef unsigned long long Word;
typedef unsigned short W;
typedef Word (*Proc)(Handle, D, Word, Word);
typedef struct {
    D style;
    Proc proc;
    int classBytes, windowBytes;
    Handle instance, icon, cursor, background;
    const W *menu, *name;
} Class;
#define API __declspec(dllimport)
API Handle GetModuleHandleW(const W *);
API __declspec(noreturn) void ExitProcess(D);
API Handle CreateEventW(Handle, int, int, const W *);
API int CloseHandle(Handle);
API D WaitForSingleObject(Handle, D);
API int SetEvent(Handle);
API Handle GlobalAlloc(D, Word);
API Handle GlobalLock(Handle);
API int GlobalUnlock(Handle);
#ifdef VIEW
API D GlobalFlags(Handle);
#endif
API D GetLastError(void);
API void SetLastError(D);
API W RegisterClassW(const Class *);
API Handle CreateWindowExW(D, const W *, const W *, D, int, int, int, int, Handle, Handle, Handle,
                           Handle);
API Word DefWindowProcW(Handle, D, Word, Word);
API int DestroyWindow(Handle);
API int OpenClipboard(Handle);
API int EmptyClipboard(void);
API Handle SetClipboardData(D, Handle);
API Handle GetClipboardData(D);
API int IsClipboardFormatAvailable(D);
API int CloseClipboard(void);
API D GetClipboardSequenceNumber(void);
#define CHECK(condition, n)                                                                        \
    do {                                                                                           \
        if (!(condition))                                                                          \
            ExitProcess(n);                                                                        \
    } while (0)

// Desktop Win32, Windows LLP64, with only application-defined window procedures.
#include "../editor/windows.h"
typedef struct {
    U size, style;
    Proc proc;
    int classBytes, windowBytes;
    H instance, icon, cursor, background;
    const W *menu, *name;
    H small;
} ClassEx;
_Static_assert(sizeof(Class) == 72 && sizeof(ClassEx) == 80, "64-bit class sizes");
API H GetStdHandle(U);
API U GetLastError(void);
API void SetLastError(U);
API W RegisterClassExW(const ClassEx *);
API int GetClassInfoW(H, const W *, Class *);
API int GetClassInfoExW(H, const W *, ClassEx *);
API int UnregisterClassW(const W *, H);
API U GetClassLongW(H, int);
API Word GetClassLongPtrW(H, int);
API U SetClassLongW(H, int, int);
API Word SetClassLongPtrW(H, int, Word);
API int GetWindowLongW(H, int);
API Word GetWindowLongPtrW(H, int);
API int SetWindowLongW(H, int, int);
API Word SetWindowLongPtrW(H, int, Word);
API Word CallWindowProcW(Proc, H, U, Word, Word);
API int GetClassNameW(H, W *, int);
API U RealGetWindowClassW(H, W *, U);
API int IsWindowUnicode(H);
API int IsWindow(H);
API H FindWindowW(const W *, const W *);
API Word SendMessageW(H, U, Word, Word);

#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
#define COUNT(a) (sizeof(a) / sizeof(*(a)))
#define MARK 0x12345678u
#define ATOM(x) ((const W *)(Word)(x))
#define OBS(x)                                                                                     \
    do {                                                                                           \
        SetLastError(MARK);                                                                        \
        U observed = (U)(x);                                                                       \
        note(observed);                                                                            \
        note(GetLastError());                                                                      \
    } while (0)
enum {
    Detail = 0x8001,
    Other = 0x8002,
    ClassProc = -24,
    WindowProc = -4,
    Instance = -6,
    User = -21
};
static U output[96], used;
static void note(U v) {
    CHECK(used < 95, 100);
    output[used++] = v;
}
static inline void both(Word x) {
    note((U)x);
    note(x >> 32);
}
static __declspec(noreturn) void done(void) {
    U n;
    output[95] = used;
    ExitProcess(
        WriteFile(GetStdHandle(-11), output, sizeof output, &n, 0) && n == sizeof output ? 0 : 101);
}
static inline Word basic(H h, U msg, Word w, Word l) {
    if (msg == Detail)
        return (w ^ l) + 7;
    return DefWindowProcW(h, msg, w, l);
}
static inline H owner(void) {
    return GetModuleHandleW(0);
}
static inline H make(const W *name) {
    return CreateWindowExW(0, name, L"隠し窓", 0x80000000, 11, 14, 61, 33, 0, 0, owner(), 0);
}
static inline W setup(const W *name, Proc proc, int cls, int win) {
    ClassEx c = {sizeof c, 0, proc, cls, win, owner(), 0, 0, 0, 0, name, 0};
    W id = RegisterClassExW(&c);
    CHECK(id, 1);
    return id;
}
static inline int equal(const W *a, const W *b) {
    if (!a || !b)
        return a == b;
    for (U i = 0; i < 64; i++) {
        if (a[i] != b[i])
            return 0;
        if (!a[i])
            return 1;
    }
    return 0;
}

// Windows-31J at the root window, Unicode in the child input controls.
// No dependency on the host locale or on the order of the processes.
typedef struct {
    U style;
    Proc proc;
    int classBytes, windowBytes;
    H instance, icon, cursor, background;
    const char *menu, *name;
} NarrowClass;
_Static_assert(sizeof(NarrowClass) == 72, "WNDCLASSA");
API U GetACP(void);
API int WideCharToMultiByte(U, U, const W *, int, char *, int, const char *, int *);
API W RegisterClassA(const NarrowClass *);
API H CreateWindowExA(U, const char *, const char *, U, int, int, int, int, H, H, H, H);
API Word DefWindowProcA(H, U, Word, Word);
API int GetMessageA(Message *, H, U, U);
API Word DispatchMessageA(const Message *);
API int IsWindowUnicode(H);
API H FindWindowA(const char *, const char *);
API Word SendMessageA(H, U, Word, Word);
API int PostMessageA(H, U, Word, Word);
API int TextOutA(H, int, int, const char *, int);
API int GetTextExtentPoint32A(H, const char *, int, Size *);
static int to_bytes(const W *s, int n, char *dest) {
    int replaced = 0;
    int bytes = WideCharToMultiByte(932, 0, s, n, dest, 128, 0, &replaced);
    CHECK(bytes > 0 && !replaced, 51);
    return bytes;
}
static char local_name[128], remote_name[128];
static void register_root(Proc proc) {
    CHECK(GetACP() == 932, 52);
    to_bytes(LOCAL, -1, local_name);
    to_bytes(REMOTE, -1, remote_name);
    NarrowClass c = {0, proc, 0, 0, instance, 0, 0, 0, 0, local_name};
    CHECK(RegisterClassA(&c), 53);
}
static H create_root(void) {
    H h = CreateWindowExA(0, local_name, local_name, 0x80000000, Origin, 28, 464, 328, 0, 0,
                          instance, 0);
    CHECK(h && !IsWindowUnicode(h) && FindWindowW(LOCAL, 0) == h, 54);
    return h;
}
static int put_bytes(H dc, int x, int y, const W *text, U n) {
    char bytes[128];
    int length = to_bytes(text, n, bytes);
    return TextOutA(dc, x, y, bytes, length);
}
static int measure_bytes(H dc, const W *text, U n, Size *size) {
    char bytes[128];
    int length = to_bytes(text, n, bytes);
    return GetTextExtentPoint32A(dc, bytes, length, size);
}
#define FIND_RECIPIENT() FindWindowA(remote_name, 0)
#define SEND_LETTER SendMessageA
#define POST_CLOSE PostMessageA
#define DEFAULT_ROOT DefWindowProcA
#define READ_NEXT GetMessageA
#define DISPATCH_NEXT DispatchMessageA
#define DRAW_LABEL put_bytes
#define MEASURE_LABEL measure_bytes

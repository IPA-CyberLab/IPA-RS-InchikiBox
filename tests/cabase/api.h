// Hidden, noninteractive windows with private application classes only.
// Compare the callback's character format with the registration API,
// independently of the entry point used to create the instance.
#include "../classes/api.h"
typedef struct {
    U style;
    Proc proc;
    int classBytes, windowBytes;
    H instance, icon, cursor, background;
    const char *menu, *name;
} AnsiClass;
typedef struct {
    U size, style;
    Proc proc;
    int classBytes, windowBytes;
    H instance, icon, cursor, background;
    const char *menu, *name;
    H small;
} AnsiClassEx;
typedef struct {
    void *arg;
    H module, menu, parent;
    int height, width, y, x;
    U style;
    const void *text, *name;
    U extra;
} Create;
_Static_assert(sizeof(AnsiClass) == 72 && sizeof(AnsiClassEx) == 80 && sizeof(Create) == 80, "ABI");
API W RegisterClassA(const AnsiClass *);
API W RegisterClassExA(const AnsiClassEx *);
API int GetClassInfoA(H, const char *, AnsiClass *);
API int GetClassInfoExA(H, const char *, AnsiClassEx *);
API int UnregisterClassA(const char *, H);
API H CreateWindowExA(U, const char *, const char *, U, int, int, int, int, H, H, H, H);
API Word DefWindowProcA(H, U, Word, Word);
API Word CallWindowProcA(Proc, H, U, Word, Word);
API Word GetWindowLongPtrA(H, int);
API Word SetWindowLongPtrA(H, int, Word);
API int GetWindowLongA(H, int);
API int SetWindowLongA(H, int, int);
API Word GetClassLongPtrA(H, int);
API Word SetClassLongPtrA(H, int, Word);
API U GetClassLongA(H, int);
API U SetClassLongA(H, int, int);
API H FindWindowA(const char *, const char *);
API H FindWindowExA(H, H, const char *, const char *);
API int SetWindowTextA(H, const char *);
API int SetWindowTextW(H, const W *);
API int GetWindowTextA(H, char *, int);
API int GetWindowTextLengthW(H);
API int GetWindowTextLengthA(H);
API int GetClassNameA(H, char *, int);
API Word SendMessageA(H, U, Word, Word);
enum { OnCreate = 1, OnNC = 129, OnSet = 12, OnRead = 13, OnCount = 14, WMChar = 258 };
enum { WideClass = 1, WideCreate = 2, CreateAtom = 4, Extended = 8, Empty = 16, Null = 32 };
static int ansi, tracing, creation;
static W atom;
static Proc replaced;
static const char key[] = "WorkshopAC";
static const W widekey[] = L"WorkshopAC";
static const char *aname = key, *atitle = "South";
static const W *wname = widekey, *wtitle = L"South";
static int cookie;
static inline void name_fields(const void *p) {
    note(!!p);
    note((Word)p > 65535);
    if ((Word)p > 65535) {
        const unsigned char *s = (const unsigned char *)p;
        note(s[0]);
        note(s[0] ? s[1] : 0);
    } else
        note((Word)p == atom);
}
static Word receive(H h, U m, Word w, Word l) {
    if (tracing && (m == OnRead || m == OnSet || m == OnCount || m == WMChar)) {
        note(m);
        note((U)w);
        note(l != 0);
        if (m == OnSet && l)
            name_fields((void *)l);
    }
    if (creation && (m == OnNC || m == OnCreate)) {
        const Create *c = (const Create *)l;
        note(m);
        note(IsWindowUnicode(h));
        note(c->arg == &cookie);
        note(c->module == owner());
        note(!c->parent && !c->menu);
        name_fields(c->name);
        name_fields(c->text);
    }
    if (m == Detail)
        return (w ^ l) + 37;
    return ansi ? DefWindowProcA(h, m, w, l) : DefWindowProcW(h, m, w, l);
}
static inline H make_class(U mode, int observe) {
    ansi = !(mode & WideClass);
    if (ansi) {
        if (mode & Extended) {
            AnsiClassEx c = {sizeof c, 3, receive, 16, 16, owner(), 0, 0, 0, 0, aname, 0};
            atom = RegisterClassExA(&c);
        } else {
            AnsiClass c = {3, receive, 16, 16, owner(), 0, 0, 0, 0, aname};
            atom = RegisterClassA(&c);
        }
    } else
        atom = setup(wname, receive, 16, 16);
    CHECK(atom, 11);
    creation = observe;
    H h;
    int byid = mode & CreateAtom;
    if (mode & WideCreate)
        h = CreateWindowExW(0, byid ? ATOM(atom) : wname,
                            mode & Null    ? 0
                            : mode & Empty ? L""
                                           : wtitle,
                            0x80000000, 12, 16, 128, 62, 0, 0, owner(), &cookie);
    else
        h = CreateWindowExA(0, byid ? (const char *)(Word)atom : aname,
                            mode & Null    ? 0
                            : mode & Empty ? ""
                                           : atitle,
                            0x80000000, 12, 16, 128, 62, 0, 0, owner(), &cookie);
    creation = 0;
    CHECK(h, 12);
    note(IsWindowUnicode(h));
    return h;
}
static inline void shutdown(H h) {
    CHECK(DestroyWindow(h), 13);
    CHECK(UnregisterClassA((const char *)(Word)atom, owner()), 14);
    done();
}
static inline void probe_creation(U mode) {
    H h = make_class(mode, 1);
    note(FindWindowA(aname, 0) == h);
    note(FindWindowW(wname, 0) == h);
    note(FindWindowExA(0, 0, aname, mode & (Null | Empty) ? "" : atitle) == h);
    note(FindWindowA((const char *)(Word)atom, 0) == h);
    note(SendMessageA(h, Detail, 4, 13));
    note(SendMessageW(h, Detail, 4, 13));
    shutdown(h);
}
static inline void probe_text(U mode, int count, int setwide, int direct) {
    H h = make_class(mode, 0);
    tracing = 1;
    if (setwide)
        OBS(direct ? SetWindowTextW(h, L"Market") : SendMessageW(h, OnSet, 0, (Word)L"Market"));
    else
        OBS(direct ? SetWindowTextA(h, "Market") : SendMessageA(h, OnSet, 0, (Word) "Market"));
    OBS(GetWindowTextLengthA(h));
    OBS(GetWindowTextLengthW(h));
    char a[12];
    W b[12];
    for (U i = 0; i < 12; i++) {
        a[i] = '#';
        b[i] = 0x2222;
    }
    OBS(direct ? GetWindowTextA(h, a, count) : SendMessageA(h, OnRead, count, (Word)a));
    OBS(direct ? GetWindowTextW(h, b, count) : SendMessageW(h, OnRead, count, (Word)b));
    tracing = 0;
    for (U i = 0; i < 10; i++) {
        note((unsigned char)a[i]);
        note(b[i]);
    }
    shutdown(h);
}
static inline void probe_info(U mode) {
    H h = make_class(mode, 0);
    AnsiClass aa;
    AnsiClassEx ax;
    Class wc;
    ax.size = sizeof ax;
    const char *a = mode & CreateAtom ? (const char *)(Word)atom : aname;
    const W *s = mode & CreateAtom ? ATOM(atom) : wname;
    OBS(!!GetClassInfoA(owner(), a, &aa));
    note(aa.proc == receive);
    note(aa.instance == owner());
    note(aa.style);
    note(aa.windowBytes);
    note(aa.classBytes);
    note(aa.name == a);
    OBS(!!GetClassInfoExA(owner(), a, &ax));
    note(ax.size);
    note(ax.proc == receive);
    note(ax.name == a);
    OBS(!!GetClassInfoW(owner(), s, &wc));
    note(wc.proc == receive);
    note(wc.name == s);
    aa.name = aname;
    OBS(!!RegisterClassA(&aa));
    note(GetClassLongA(h, -32) == atom);
    note(GetClassLongPtrA(h, ClassProc) == (Word)receive);
    note(GetWindowLongPtrA(h, WindowProc) == (Word)receive);
    note(GetClassLongPtrW(h, ClassProc) == (Word)receive);
    note(GetWindowLongPtrW(h, WindowProc) == (Word)receive);
    OBS(!!UnregisterClassA(a, owner()));
    shutdown(h);
}
static Word delegate(H h, U m, Word w, Word l) {
    Word x = CallWindowProcA(replaced, h, m, w, l);
    if (m == Detail)
        return x + 100;
    return x;
}
static inline void probe_slots(void) {
    H h = make_class(Extended, 0);
    OBS(SetClassLongA(h, 0, 0x11223344));
    OBS(GetClassLongW(h, 0));
    OBS(SetWindowLongA(h, 4, 0x22334455));
    OBS(GetWindowLongA(h, 4));
    both(SetClassLongPtrA(h, 8, 0x12345678ab11cd17ull));
    both(GetClassLongPtrW(h, 8));
    both(SetWindowLongPtrA(h, User, 0xabcd123456781234ull));
    both(GetWindowLongPtrW(h, User));
    replaced = (Proc)SetWindowLongPtrA(h, WindowProc, (Word)delegate);
    CHECK(replaced, 16);
    note(replaced == receive);
    note(SendMessageA(h, Detail, 11, 13));
    note(SendMessageW(h, Detail, 11, 13));
    char title[8];
    OBS(GetWindowTextA(h, title, 8));
    note(title[0]);
    CHECK(SetWindowLongPtrA(h, WindowProc, (Word)replaced) == (Word)delegate, 17);
    note(SendMessageA(h, Detail, 11, 13));
    shutdown(h);
}

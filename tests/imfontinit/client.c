// Distinguish a zero LOGFONT from untouched storage. No face names are exported.
#include "../imfont/api.h"
typedef H Q;
typedef U D;
#include "../msipkg/report.h"
static void field(U n) {
    if (pos)
        append(",");
    number(n);
}
static void observe(H ic, int wide) {
    union {
        WideFont w;
        AnsiFont a;
        Byte bytes[sizeof(WideFont) + 4];
    } f;
    for (unsigned i = 0; i < sizeof f.bytes; i++)
        ((volatile Byte *)f.bytes)[i] = 0x7d;
    int ok = wide ? ImmGetCompositionFontW(ic, &f.w) : ImmGetCompositionFontA(ic, &f.a);
    unsigned size = wide ? sizeof f.w : sizeof f.a;
    U prefix = 0, name = 0, changed = 0, tail = 0;
    for (unsigned i = 0; i < size; i++) {
        if (i < sizeof(Prefix))
            prefix |= f.bytes[i];
        else
            name |= f.bytes[i];
        changed |= f.bytes[i] ^ 0x7d;
    }
    for (unsigned i = size; i < sizeof f.bytes; i++)
        tail |= f.bytes[i] ^ 0x7d;
    field(!!ok);
    field(!prefix);
    field(!name);
    field(!changed);
    field(!tail);
    field(!f.w.p.height);
    field(!f.w.p.width);
    field(!f.w.p.weight);
    field(!f.w.p.charset);
    field(f.w.p.charset == 1);
    field(f.w.p.charset == 128);
    field(wide ? !f.w.name[0] : !f.a.name[0]);
}
static void inspect(H ic) {
    field(!!ic);
    observe(ic, 1);
    observe(ic, 0);
}
void start(void) {
    Class c = {0, DefWindowProcW, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"InitialComposition"};
    CHECK(RegisterClassW(&c), 1);
    H root = CreateWindowExW(0, c.name, c.name, 0x80000000, 0, 0, 144, 76, 0, 0, c.instance, 0);
    CHECK(root, 2);
    SetFocus(root);
    H ic = ImmGetContext(root);
    inspect(ic);
    H other = ImmCreateContext();
    inspect(other);
    if (other)
        CHECK(ImmDestroyContext(other), 3);
    if (ic)
        CHECK(ImmReleaseContext(root, ic), 4);
    CHECK(DestroyWindow(root), 5);
    finish(0);
}

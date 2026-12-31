// A message sent only to an off-screen window created by this thread.
// Observe callback order, details and any queued WM_CHAR separately.
#include "../editor/windows.h"
typedef U D;
typedef H Q;
API Word SendMessageW(H, U, Word, Word);
API int PeekMessageW(Message *, H, U, U, U);
#define CHECK(c, e)                                                                                \
    do {                                                                                           \
        if (!(c))                                                                                  \
            ExitProcess(e);                                                                        \
    } while (0)
#include "../msipkg/report.h"
enum { ImeChar = 0x286, Char = 0x102 };
static U count;
static Word value, info;
static void field(U n) {
    if (pos)
        append(",");
    number(n);
}
static Word procedure(H h, U msg, Word wp, Word lp) {
    if (msg == Char) {
        count++;
        value = wp;
        info = lp;
        return 27;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
static void inspect(H h, U cp, U flags) {
    count = 0;
    value = info = 0;
    field((U)SendMessageW(h, ImeChar, cp, flags));
    field(count);
    field((U)value);
    field((U)info);
    Message m;
    int found = PeekMessageW(&m, h, Char, Char, 1);
    field(!!found);
    field(found ? (U)m.wp : 0);
    field(found ? (U)m.lp : 0);
    if (found)
        DispatchMessageW(&m);
    field(count);
    field((U)value);
    field((U)info);
    field(!!PeekMessageW(&m, h, Char, Char, 1));
}
void start(void) {
    Class c = {0, procedure, 0, 0, GetModuleHandleW(0), 0, 0, 0, 0, L"IbImeChar"};
    CHECK(RegisterClassW(&c), 2);
    H root =
        CreateWindowExW(0, c.name, c.name, 0x80000000, -200, -200, 128, 64, 0, 0, c.instance, 0);
    CHECK(root, 3);
    H child =
        CreateWindowExW(0, c.name, c.name, 0x40000000, 0, 0, 40, 20, root, (H)1, c.instance, 0);
    CHECK(child, 4);
    inspect(root, 'A', 1);
    inspect(root, 0x65e5, 0x1e0003);
    inspect(child, 0x672c, 0);
    CHECK(DestroyWindow(root), 5);
    finish(0);
}

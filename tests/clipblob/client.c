#include "../clipmeta/api.h"
static D first, second;
static D key(D id) {
    return id == first ? 1 : id == second ? 2 : id ? 3 : 0;
}
static void observe(void) {
    D order[] = {second, first};
    note(CountClipboardFormats());
    note(key(GetPriorityClipboardFormat(order, 2)));
    note(IsClipboardFormatAvailable(first));
    note(IsClipboardFormatAvailable(second));
    D a = EnumClipboardFormats(0);
    note(key(a));
    note(key(a ? EnumClipboardFormats(a) : 0));
    for (D i = 0; i < 2; i++) {
        H h = GetClipboardData(order[i]);
        note(!!h);
        note(h && h == GetClipboardData(order[i]));
        Q size = h ? GlobalSize(h) : 0;
        Byte *b = h ? GlobalLock(h) : 0;
        note(!!b);
        for (D j = 0; j < 4; j++)
            note(b && j < size ? b[j] : 999);
        if (b)
            GlobalUnlock(h);
    }
}
void start(void) {
    begin();
    first = RegisterClipboardFormatW(L"IB.文書.1");
    second = RegisterClipboardFormatW(L"IB.文書.2");
    CHECK(first && second && first != second, 7);
    put(first, "a\0bc", 4);
    observe();
    put(second, "D\0\0F", 4);
    observe();
    put(first, "xyz!", 4);
    observe();
    reopen(window);
    observe();
    done();
}

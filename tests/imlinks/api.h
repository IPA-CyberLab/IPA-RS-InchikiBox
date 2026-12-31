#include "../caret/api.h"
API H ImmCreateContext(void);
API int ImmDestroyContext(H);
API H ImmAssociateContext(H, H);
API int ImmAssociateContextEx(H, H, U);
enum { Children = 1, Default = 16, SkipDetached = 32 };
static H child(H parent, Word id) {
    H w = CreateWindowExW(0, L"InchikiCaret", L"", 0x40000000, 0, 0, 30, 16, parent, (H)id,
                          GetModuleHandleW(0), 0);
    CHECK(w, 4);
    return w;
}
static H current(H w) {
    H ic = ImmGetContext(w);
    if (ic)
        CHECK(ImmReleaseContext(w, ic), 5);
    return ic;
}

// All windows and the new input context belong to this thread. Record
// only identities relative to the two contexts, never system handles.
#include "api.h"
typedef U D;
typedef H Q;
#include "../msipkg/report.h"
static H original, custom;
static void field(U n) {
    if (pos)
        append(",");
    number(n);
}
static void identify(H ic) {
    field(!ic ? 0 : ic == original ? 1 : ic == custom ? 2 : 3);
}
static void snapshot(H root, H a, H b, H nested) {
    identify(current(root));
    identify(current(a));
    identify(current(b));
    identify(current(nested));
}
void start(void) {
    H root = popup(0, 0);
    H a = child(root, 1), b = child(root, 2), nested = child(a, 3);
    original = current(root);
    custom = ImmCreateContext();
    field(original != 0);
    field(custom != 0);
    if (!custom) {
        CHECK(DestroyWindow(root), 6);
        finish(0);
    }
    snapshot(root, a, b, nested);
    identify(ImmAssociateContext(a, custom));
    identify(ImmAssociateContext(b, 0));
    snapshot(root, a, b, nested);
    field(!!ImmAssociateContextEx(root, custom, Children | SkipDetached));
    snapshot(root, a, b, nested);
    H later = child(root, 4);
    identify(current(later));
    field(!!ImmAssociateContextEx(root, custom, Children));
    snapshot(root, a, b, nested);
    identify(current(later));
    field(!!ImmAssociateContextEx(a, custom, Default));
    snapshot(root, a, b, nested);
    field(!!ImmAssociateContextEx(root, 0, Children | Default));
    snapshot(root, a, b, nested);
    identify(current(later));
    identify(ImmAssociateContext(a, 0));
    identify(ImmAssociateContext(a, original));
    identify(current(a));
    CHECK(DestroyWindow(root), 7);
    field(!!ImmDestroyContext(custom));
    finish(0);
}

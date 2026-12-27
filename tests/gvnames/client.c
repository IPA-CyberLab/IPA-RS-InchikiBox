#include "../gvword/api.h"
void start(void) {
    begin();
    U v = 0x11443322;
    CHECK(!RegSetValueExW(root, 0, 0, 4, &v, 4), 89);
    probe(root, 0, 0, Any, Big, 7);
    probe(root, L"", L"", 16, Big, 7);
    probe(ROOT, path, 0, 24, Big, 7);
    probe(ROOT, path, L"", 16, Big, 7);
    finish();
}

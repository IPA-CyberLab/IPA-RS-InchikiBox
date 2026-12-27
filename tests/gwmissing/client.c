#include "../gvword/api.h"
void start(void) {
    begin();
    get(Any, 8);
    get(Zero | Any, 8);
    probe(root, Branch, 0, Any, 8, 7);
    probe(root, Branch, EntryName, Zero | Any, 8, 7);
    probe(root, L"", 0, Zero | Any, 8, 7);
    finish();
}

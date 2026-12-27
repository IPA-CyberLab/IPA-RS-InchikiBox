#include "../gvword/api.h"
void start(void) {
    begin();
    get(0, Big);
    get(Zero, Big);
    size(Any);
    probe(root, Branch, 0, 0, Big, 7);
    probe(root, Branch, EntryName, Zero, Big, 7);
    probe(root, L"", 0, Zero, Big, 7);
    finish();
}

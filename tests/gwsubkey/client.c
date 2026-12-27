#include "../gvword/api.h"
void start(void) {
    begin();
    H k = branch(root, Branch);
    write_value(k, 9090);
    shut(k);
    probe(root, Branch, EntryName, Any, 3, 7);
    probe(root, Branch, EntryName, 16, 0, 5);
    probe(root, Branch, EntryName, 0x10010, Big, 7);
    probe(root, Branch, EntryName, 0x20010, Big, 7);
    probe(root, Branch, EntryName, 0x30010, Big, 7);
    gone(root, Branch);
    finish();
}

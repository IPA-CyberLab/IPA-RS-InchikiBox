#include "../gvword/api.h"
void start(void) {
    begin();
    H k = branch(root, Branch);
    write_value(k, 12345);
    shut(k);
    probe(root, Branch, EntryName, 16, 4, 7);
    probe(root, Branch, EntryName, 0, 3, 7);
    probe(root, Branch, EntryName, 0, 4, 5);
    probe(root, Branch, EntryName, 0x10010, 4, 7);
    probe(root, Branch, EntryName, 0x30010, 4, 7);
    gone(root, Branch);
    finish();
}

#include "../gvword/api.h"
void start(void) {
    begin();
    blob(4, 4);
    H k = reopen(2);
    probe(k, 0, EntryName, Any, 4, 7);
    probe(k, 0, EntryName, 16 | Zero, 4, 7);
    probe(k, 0, EntryName, Any, 4, 5);
    shut(k);
    finish();
}

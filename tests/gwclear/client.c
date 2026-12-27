#include "../gvword/api.h"
void start(void) {
    begin();
    blob(4, 4);
    for (U i = 0; i < 8; i++)
        probe(root, 0, EntryName, Any | Zero, 1, i);
    finish();
}

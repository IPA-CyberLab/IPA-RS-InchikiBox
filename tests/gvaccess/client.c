#include "../gvword/api.h"
void start(void) {
    begin();
    blob(4, 4);
    H limited = reopen(2);
    probe(limited, 0, EntryName, 0, 4, 7);
    probe(limited, 0, EntryName, Zero, 4, 7);
    shut(limited);
    limited = reopen(1);
    probe(limited, 0, EntryName, 0, 4, 7);
    shut(limited);
    finish();
}

#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    write_value(root, 12);
    subscribe(root, LastSet);
    note(RegDeleteValueW(root, L"不在"));
    sample(signal, 0);
    note(RegDeleteValueW(root, EntryName));
    sample(signal, 500);
    complete();
}

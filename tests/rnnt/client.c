#include "../rnvalue/api.h"
void start(void) {
    begin();
    signal = event(0);
    subscribe(root, LastSet);
    Text name = {4, 6, EntryName};
    U value = 7;
    note(NtSetValueKey(root, &name, 0, 4, &value, 4));
    sample(signal, 500);
    reset(signal);
    subscribe(root, LastSet);
    note(NtDeleteValueKey(root, &name));
    sample(signal, 500);
    complete();
}

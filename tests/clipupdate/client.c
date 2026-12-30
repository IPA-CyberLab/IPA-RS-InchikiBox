#include "../clipmeta/api.h"
static void read_formats(D capacity) {
    D list[6], required = Marker;
    for (D i = 0; i < COUNT(list); i++)
        list[i] = Marker;
    SetLastError(Marker);
    note(GetUpdatedClipboardFormats(list, capacity, &required));
    note(GetLastError());
    note(required);
    for (D i = 0; i < COUNT(list); i++)
        note(list[i]);
}
void start(void) {
    begin();
    read_formats(0);
    read_formats(6);
    put(UnicodeText, L"X", 4);
    read_formats(0);
    read_formats(1);
    read_formats(6);
    reopen(0);
    read_formats(0);
    read_formats(1);
    read_formats(3);
    read_formats(4);
    read_formats(6);
    done();
}

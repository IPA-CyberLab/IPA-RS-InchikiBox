// Preserve *all* bytes of the two failure outputs and the first word
// beyond each structure. Do not infer byte ranges from the timestamps.
#include "../ntpath/path.h"
static void missing(Attr *a) {
    prepare();
    note(NtQueryAttributesFile(a, &data));
    note(GetLastError());
    for (U i = 0; i < 11; i++)
        note(data.x[i]);
    prepare();
    note(NtQueryFullAttributesFile(a, &data));
    note(GetLastError());
    for (U i = 0; i < 15; i++)
        note(data.x[i]);
}
void start(void) {
    setup();
    missing(target(directory, L"unseen"));
    missing(target(directory, L"missing\\child.txt"));
    missing(target(file, L"a"));
    end_scan();
}

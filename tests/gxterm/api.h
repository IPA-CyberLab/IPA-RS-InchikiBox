// Compare the stored bytes, the Win32 size estimate and the fetched value.
// The caller always supplies a longer readable string than the prefix,
// with an explicit zero or nonzero WCHAR immediately beyond that prefix.
#include "../gvword/api.h"
static void compare_prefix(U native, U type, const W *data, U bytes) {
    if (native) {
        Text name = {sizeof EntryName - 2, sizeof EntryName, EntryName};
        CHECK(!NtSetValueKey(root, &name, 0, type, data, bytes), 73);
    } else
        store(type, data, bytes);
    U value[8] = {0}, n = sizeof value, actual = 0;
    CHECK(!RegQueryValueExW(root, EntryName, 0, &actual, value, &n), 74);
    CHECK(n <= sizeof value, 75);
    note(actual);
    note(n);
    for (U i = 0; i < n; i += 4)
        note(value[i / 4]);
    size(Any);
    get(Any, Big);
    get(Any | Zero, bytes);
    get(Any | Zero, bytes + 2);
}

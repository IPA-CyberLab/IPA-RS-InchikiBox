// Test only the per-process environment and a fresh, disposable HKCU key.
#include "../rnvalue/api.h"
API U RegGetValueW(H, const W *, const W *, U, U *, void *, U *);
API int SetEnvironmentVariableW(const W *, const W *);
enum { Any = 0xffff, Raw = 0x10000000, Zero = 0x20000000, Small = 4, Big = 64 };
static U storage[17];
static inline void probe(H key, const W *subkey, const W *entry, U flags, U cap, U outputs) {
    CHECK(cap <= Big, 82);
    for (U i = 0; i < 17; i++)
        storage[i] = 0x4c4c4c4c;
    U type = 0x1111, n = cap;
    SetLastError(0x5211);
    U rc = RegGetValueW(key, subkey, entry, flags, outputs & 1 ? &type : 0,
                        outputs & 2 ? storage : 0, outputs & 4 ? &n : 0);
    U e = GetLastError();
    note(rc);
    note(e);
    note(type);
    note(n);
    const B *data = (const B *)storage;
    // Buffer contents on failure are unspecified unless ZEROONFAILURE
    // applies. Always verify the guard outside the supplied capacity.
    U clear = 1, guard = 1;
    for (U i = cap; i < sizeof storage; i++)
        if (data[i] != 0x4c)
            guard = 0;
    for (U i = 0; i < cap; i++)
        if (data[i])
            clear = 0;
    note(guard | ((rc && (flags & Zero) && (outputs & 2) && clear) << 1));
    if (!rc && (outputs & 2)) {
        CHECK(n <= cap, 83);
        for (U i = 0; i < n; i += 4) {
            U v = 0;
            for (U j = 0; j < 4 && i + j < n; j++)
                v |= (U)data[i + j] << (8 * j);
            note(v);
        }
    }
}
static inline void get(U flags, U cap) {
    probe(root, 0, EntryName, flags, cap, 7);
}
static inline void size(U flags) {
    probe(root, 0, EntryName, flags, Big, 5);
}
static inline void store(U type, const void *data, U n) {
    CHECK(!RegSetValueExW(root, EntryName, 0, type, data, n), 84);
}
static inline void blob(U type, U n) {
    const U data[] = {0x10203040, 0x86aabbcc, 0xffee7733};
    CHECK(n <= sizeof data, 85);
    store(type, data, n);
}
static inline void strings(U type, const W *text, U n) {
    store(type, text, n);
    size(0);
    get(0, n);
    get(Zero, n);
    get(Any, Big);
    get(Zero, n + 2);
    get(Zero, n + 4);
}
static inline void env(const W *value, const W *format, U n) {
    CHECK(SetEnvironmentVariableW(L"InchikiBox_GV", value), 86);
    store(2, format, n);
}
#define FORMAT L"左%InchikiBox_GV%右"

// Expected bus metadata, independent of the runtime's registry decoder.
// Each size includes the final NUL and all embedded MULTI_SZ separators.
#define MEMORY_A "\x89\xbc\x91\x7a\x83\x81\x83\x82\x83\x8a\x91\x95\x92\x75"
#define PROP(sp, io, type, wide, narrow)                                                           \
    { sp, io, type, (const B *)(wide), (const B *)(narrow), sizeof(wide), sizeof(narrow) }
typedef struct {
    U sp, io, type;
    const B *w, *a;
    U nw, na;
} Expected;
static const Expected values[] = {
    PROP(0, 0, 1, L"InchikiBox 仮想メモリ装置", "InchikiBox " MEMORY_A),
    PROP(1, 1, 7, L"ROOT\\INCHIKI\0", "ROOT\\INCHIKI\0"),
    PROP(2, 2, 7, L"INCHIKI\\Memory\0INCHIKI\\Virtual\0", "INCHIKI\\Memory\0INCHIKI\\Virtual\0"),
    PROP(7, 5, 1, L"InchikiBox", "InchikiBox"),
    PROP(8, 6, 1, L"{407A6F75-92E0-4C75-B1CD-BE56294126D7}",
         "{407A6F75-92E0-4C75-B1CD-BE56294126D7}"),
    PROP(11, 8, 1, L"InchikiBox", "InchikiBox"),
    PROP(12, 9, 1, L"仮想メモリ装置 0", MEMORY_A " 0"),
    PROP(13, 10, 1, L"仮想バス 0", "\x89\xbc\x91\x7a\x83\x6f\x83\x58 0"),
    PROP(22, 15, 1, L"ROOT", "ROOT"),
};
#undef PROP
#undef MEMORY_A
static int equal(const B *left, const B *right, U n) {
    for (U i = 0; i < n; ++i)
        if (left[i] != right[i])
            return 0;
    return 1;
}

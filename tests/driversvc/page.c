// Only for the interpreted service session. A failed DriverEntry must
// not trigger Unload. Writable image state must reset between starts.
#define DriverEntry install_page
#include "../buffered/volume.c"
#undef DriverEntry
static volatile U starts;
U DriverEntry(Driver *d, Unicode *path) {
    static const W expected[] =
        L"\\Registry\\Machine\\System\\CurrentControlSet\\Services\\IBoxTest-F64A19D5";
    if (starts++)
        return 0xc000000d;
    if (!path || path->bytes != sizeof(expected) - 2 || path->max != sizeof(expected))
        return 0xc0000022;
    for (U i = 0; i < sizeof(expected) / 2; i++)
        if (path->text[i] != expected[i])
            return 0xc0000022;
    return install_page(d, path);
}

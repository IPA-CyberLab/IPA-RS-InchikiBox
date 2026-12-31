#include "../pathslots/output.h"
typedef struct {
    D size;
    char name[32], label[128];
    D state;
    char id[128], key[128];
} AdapterA;
typedef struct {
    D size;
    W name[32], label[128];
    D state;
    W id[128], key[128];
} AdapterW;
typedef struct {
    char name[32];
    W spec, driver, size, extra;
    D fields, x, y, orientation, scale;
    W printer[5];
    char form[32];
    W logPixels;
    D bits, width, height, flags, frequency, suffix[8];
} ModeA;
typedef struct {
    W name[32], spec, driver, size, extra;
    D fields, x, y, orientation, scale;
    W printer[5], form[32], logPixels;
    D bits, width, height, flags, frequency, suffix[8];
} ModeW;
_Static_assert(sizeof(AdapterA) == 424 && sizeof(AdapterW) == 840, "DISPLAY_DEVICE");
_Static_assert(sizeof(ModeA) == 156 && sizeof(ModeW) == 220, "DEVMODE");
API int EnumDisplayDevicesA(const char *, D, AdapterA *, D);
API int EnumDisplayDevicesW(const W *, D, AdapterW *, D);
API int EnumDisplaySettingsA(const char *, D, ModeA *);
API int EnumDisplaySettingsW(const W *, D, ModeW *);
API int EnumDisplaySettingsExA(const char *, D, ModeA *, D);
API int EnumDisplaySettingsExW(const W *, D, ModeW *, D);
API int GetSystemMetrics(int);
API Q CreateCompatibleDC(Q);
API int DeleteDC(Q);
API int GetDeviceCaps(Q, int);
static AdapterA adapterA, monitorA;
static AdapterW adapterW, monitorW;
static ModeA a;
static ModeW w;
static int same(const char *s, const W *t) {
    for (unsigned i = 0; i < 32; ++i) {
        if ((unsigned char)s[i] != t[i])
            return 0;
        if (!t[i])
            return i != 0;
    }
    return 0;
}

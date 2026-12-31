// BITMAPINFOHEADER followed by two possible RGBQUADs.
#include "../pathslots/output.h"
typedef unsigned char B;
typedef struct {
    D size;
    int width, height;
    W planes, bits;
    D compression, bytes, xpm, ypm, colors, important, table[2];
} Info;
_Static_assert(sizeof(Info) == 48, "BITMAPINFO");
API Q CreateCompatibleDC(Q);
API int DeleteDC(Q);
API Q CreateBitmap(int, int, D, D, const void *);
API Q CreateDIBSection(Q, const Info *, D, void **, Q, D);
API int DeleteObject(Q);
API int GetDIBits(Q, Q, D, D, void *, Info *, D);
API int SetDIBits(Q, Q, D, D, const void *, const Info *, D);
static Info format(int width, int height, W bits) {
    return (Info){.size = 40, .width = width, .height = height, .planes = 1, .bits = bits};
}

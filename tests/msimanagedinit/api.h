#include "../msiuse/api.h"
#include "../msipkg/report.h"
API D MsiIsProductElevatedW(const W *, D *);
API D MsiIsProductElevatedA(const char *, D *);
API D MsiGetProductInfoW(const W *, const W *, W *, D *);
API D MsiGetProductInfoA(const char *, const char *, char *, D *);
static const W unseen[] = L"{3C978D1E-4107-4C48-9A18-3E745A9A3876}";

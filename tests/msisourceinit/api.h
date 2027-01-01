#include "../msimanagedinit/api.h"
API D MsiSourceListGetInfoA(const char *, const char *, D, D, const char *, char *, D *);
API D MsiSourceListGetInfoW(const W *, const W *, D, D, const W *, W *, D *);
API D MsiSourceListEnumSourcesA(const char *, const char *, D, D, D, char *, D *);
API D MsiSourceListEnumSourcesW(const W *, const W *, D, D, D, W *, D *);
enum { Machine = 4, Product = 0, Network = 1, URL = 2 };

#include "../msipkg/api.h"
API Q GetStdHandle(D);
API D MsiDoActionW(D, const W *);
API D MsiGetFeatureStateW(D, const W *, int *, int *);
API D MsiGetComponentStateW(D, const W *, int *, int *);
API D MsiSetFeatureStateW(D, const W *, int);
API D MsiSetFeatureStateA(D, const char *, int);
API D MsiSetInstallLevel(D, int);
static void cost(D h) {
    CHECK(!MsiDoActionW(h, L"CostInitialize"), 15);
    CHECK(!MsiDoActionW(h, L"FileCost"), 16);
    CHECK(!MsiDoActionW(h, L"CostFinalize"), 17);
}

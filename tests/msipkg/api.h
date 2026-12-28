#include "../msidb/api.h"
#include "values.h"
API D CoInitializeEx(void *, D);
API void CoUninitialize(void);
API D MsiGetSummaryInformationW(D, const W *, D, D *);
API D MsiGetSummaryInformationA(D, const char *, D, D *);
API D MsiSummaryInfoGetPropertyCount(D, D *);
API D MsiSummaryInfoGetPropertyW(D, D, D *, int *, Q *, W *, D *);
API D MsiSummaryInfoGetPropertyA(D, D, D *, int *, Q *, char *, D *);
API D MsiOpenPackageW(const W *, D *);
API D MsiOpenPackageA(const char *, D *);
API D MsiOpenPackageExW(const W *, D, D *);
API D MsiOpenPackageExA(const char *, D, D *);
API D MsiGetActiveDatabase(D);
API D MsiGetPropertyW(D, const W *, W *, D *);
API D MsiGetPropertyA(D, const char *, char *, D *);
API D MsiSetPropertyW(D, const W *, const W *);
API D MsiSetPropertyA(D, const char *, const char *);
API D MsiEvaluateConditionW(D, const W *);
API D MsiEvaluateConditionA(D, const char *);
#define WIDE_LITERAL_(x) L##x
#define WIDE_LITERAL(x) WIDE_LITERAL_(x)
#ifdef __aarch64__
#define ARCHTEXT L"Arm64;1041"
#define PACKAGE_ID WIDE_LITERAL(PACKAGE_A64)
#define PRODUCT_ID WIDE_LITERAL(PRODUCT_A64)
#else
#define ARCHTEXT L"x64;1041"
#define PACKAGE_ID WIDE_LITERAL(PACKAGE_X64)
#define PRODUCT_ID WIDE_LITERAL(PRODUCT_X64)
#endif
static void create(const W *path, const void *data, D size) {
    Q h = CreateFileW(path, 0x40000000, 0, 0, 1, 0x80, 0);
    D n = 0;
    CHECK(h != ~0ull, 10);
    CHECK(WriteFile(h, data, size, &n, 0) && n == size, 11);
    CHECK(CloseHandle(h), 12);
}

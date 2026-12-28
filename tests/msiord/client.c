// Compare only public API identities. Never call an address returned by
// number, dereference it, or export a pointer into the comparison log.
#include "../msipkg/output.h"
API Q GetModuleHandleW(const W *);
API Q GetProcAddress(Q, const char *);
static const D ordinals[] = {8,   17,  26,  32,  34,  47,  49,  51,  64,  73,
                             74,  76,  80,  103, 116, 118, 119, 120, 121, 124,
                             125, 143, 145, 159, 160, 162, 163, 166, 171};
static const char *const public_api[] = {"MsiCreateRecord",
                                         "MsiRecordGetFieldCount",
                                         "MsiRecordIsNull",
                                         "MsiRecordDataSize",
                                         "MsiRecordSetInteger",
                                         "MsiRecordGetInteger",
                                         "MsiRecordSetStringW",
                                         "MsiRecordGetStringW",
                                         "MsiRecordSetStringA",
                                         "MsiRecordGetStringA",
                                         "MsiFormatRecordW",
                                         "MsiFormatRecordA",
                                         "MsiCloseHandle",
                                         "MsiCloseAllHandles",
                                         "MsiOpenDatabaseW",
                                         "MsiOpenDatabaseA",
                                         "MsiGetDatabaseState",
                                         "MsiDatabaseIsTablePersistentW",
                                         "MsiDatabaseIsTablePersistentA",
                                         "MsiDatabaseGetPrimaryKeysW",
                                         "MsiDatabaseGetPrimaryKeysA",
                                         "MsiDatabaseOpenViewW",
                                         "MsiDatabaseOpenViewA",
                                         "MsiViewGetColumnInfo",
                                         "MsiViewExecute",
                                         "MsiViewFetch",
                                         "MsiViewClose",
                                         "MsiGetSummaryInformationW",
                                         "MsiGetSummaryInformationA",
                                         "MsiSummaryInfoGetPropertyCount",
                                         "MsiSummaryInfoGetPropertyW",
                                         "MsiSummaryInfoGetPropertyA",
                                         "MsiOpenPackageW",
                                         "MsiOpenPackageA",
                                         "MsiOpenPackageExW",
                                         "MsiOpenPackageExA",
                                         "MsiGetActiveDatabase",
                                         "MsiGetPropertyW",
                                         "MsiGetPropertyA",
                                         "MsiSetPropertyW",
                                         "MsiSetPropertyA",
                                         "MsiEvaluateConditionW",
                                         "MsiEvaluateConditionA",
                                         "MsiInstallProductW",
                                         "MsiInstallProductA",
                                         "MsiDoActionW",
                                         "MsiDoActionA",
                                         "MsiRecordReadStream",
                                         "MsiRecordSetStreamW",
                                         "MsiRecordSetStreamA",
                                         "MsiEnumProductsW",
                                         "MsiEnumProductsA",
                                         "MsiEnumRelatedProductsW",
                                         "MsiEnumRelatedProductsA",
                                         "MsiQueryProductStateW",
                                         "MsiQueryProductStateA",
                                         "MsiGetProductInfoW",
                                         "MsiGetProductInfoA",
                                         "MsiSequenceW",
                                         "MsiSequenceA",
                                         "MsiSetInternalUI",
                                         "MsiSetExternalUIW",
                                         "MsiProcessMessage",
                                         "MsiGetMode",
                                         "MsiGetComponentStateW",
                                         "MsiSetComponentStateW",
                                         "MsiGetComponentPathW",
                                         "MsiGetFeatureInfoW",
                                         "MsiGetFeatureStateW",
                                         "MsiSetFeatureStateW",
                                         "MsiGetFeatureUsageW",
                                         "MsiGetFeatureCostW",
                                         "MsiGetSourcePathW",
                                         "MsiGetTargetPathW",
                                         "MsiSetTargetPathW",
                                         "MsiSetInstallLevel",
                                         "MsiSetMode",
                                         "MsiGetLanguage",
                                         "MsiGetLastErrorRecord",
                                         "MsiRecordClearData",
                                         "MsiViewModify",
                                         "MsiViewGetErrorW",
                                         "MsiDatabaseCommit",
                                         "MsiGetFileVersionW",
                                         "MsiGetFileHashW",
                                         "MsiGetProductCodeW",
                                         "MsiGetProductInfoExW",
                                         "MsiOpenProductW",
                                         "MsiGetUserInfoW",
                                         "MsiQueryFeatureStateW",
                                         "MsiQueryComponentStateW",
                                         "MsiSetExternalUIRecord",
                                         "MsiGetFeatureValidStatesW",
                                         "MsiEnumProductsExW",
                                         "MsiEnumComponentsW",
                                         "MsiEnumFeaturesW",
                                         "MsiGetComponentPathExW",
                                         "MsiGetComponentStateA",
                                         "MsiSetComponentStateA",
                                         "MsiGetTargetPathA",
                                         "MsiSetTargetPathA",
                                         "MsiGetSourcePathA",
                                         "MsiGetFeatureStateA",
                                         "MsiSetFeatureStateA",
                                         "MsiGetFileVersionA"};
#define COUNT(a) (sizeof(a) / sizeof(*(a)))
static Q addresses[COUNT(public_api)];
void start(void) {
    D row = MsiCreateRecord(1);
    CHECK(row && !MsiCloseHandle(row), 11);
    Q dll = GetModuleHandleW(L"msi.dll");
    CHECK(dll && GetProcAddress(dll, "MsiCreateRecord"), 12);
    for (D i = 0; i < COUNT(public_api); i++)
        addresses[i] = GetProcAddress(dll, public_api[i]);
    for (D j = 0; j < COUNT(ordinals); j++) {
        Q address = GetProcAddress(dll, (const char *)(Q)ordinals[j]);
        const char *match = "none";
        if (address) {
            for (D i = 0; i < COUNT(public_api); i++)
                if (address == addresses[i]) {
                    match = public_api[i];
                    break;
                }
        }
        pos = 0;
        if (j)
            append(",");
        number(ordinals[j]);
        append("=");
        append(match);
        D written;
        CHECK(WriteFile(GetStdHandle(-11), out, pos, &written, 0) && written == pos, 13);
    }
    ExitProcess(0);
}

// Match public MSI names within this process. Only the numeric identities
// leave the process. No address resolved by ordinal is called.
#include "../ucrtdll/api.h"
API D MsiCreateRecord(D);
API D MsiCloseHandle(D);
API H GetModuleHandleW(const W *);
#define BOTH(name) #name "W", #name "A"
static const char *const names[] = {BOTH(MsiGetFileVersion),
                                    BOTH(MsiVerifyPackage),
                                    BOTH(MsiGetFileHash),
                                    BOTH(MsiGetProductInfoEx),
                                    BOTH(MsiGetProductCode),
                                    BOTH(MsiGetProductProperty),
                                    BOTH(MsiGetFeatureInfo),
                                    BOTH(MsiGetFeatureCost),
                                    BOTH(MsiEnumFeatures),
                                    BOTH(MsiEnumClients),
                                    BOTH(MsiEnumComponents),
                                    BOTH(MsiGetComponentPathEx),
                                    BOTH(MsiQueryComponentState),
                                    BOTH(MsiLocateComponent),
                                    BOTH(MsiOpenProduct),
                                    BOTH(MsiEnumComponentCosts),
                                    BOTH(MsiEnumProductsEx),
                                    BOTH(MsiEnumComponentsEx),
                                    BOTH(MsiEnumClientsEx),
                                    BOTH(MsiQueryFeatureStateEx),
                                    BOTH(MsiIsProductElevated),
                                    BOTH(MsiGetUserInfo),
                                    BOTH(MsiGetShortcutTarget),
                                    BOTH(MsiGetFeatureUsage),
                                    BOTH(MsiGetFileSignatureInformation),
                                    BOTH(MsiGetPatchInfo),
                                    BOTH(MsiEnumPatches),
                                    BOTH(MsiGetPatchInfoEx),
                                    BOTH(MsiEnumPatchesEx),
                                    BOTH(MsiGetSummaryInformation),
                                    BOTH(MsiGetSourcePath),
                                    BOTH(MsiSetTargetPath),
                                    BOTH(MsiViewGetError),
                                    BOTH(MsiGetProductInfo),
                                    BOTH(MsiFormatRecord),
                                    BOTH(MsiSetExternalUI),
                                    BOTH(MsiDatabaseImport),
                                    BOTH(MsiDatabaseExport),
                                    BOTH(MsiGetFeatureState),
                                    BOTH(MsiGetComponentState),
                                    BOTH(MsiSetFeatureAttributes),
                                    BOTH(MsiGetComponentPath),
                                    "MsiGetLastErrorRecord",
                                    "MsiGetLanguage",
                                    "MsiRecordClearData",
                                    "MsiDatabaseCommit",
                                    "MsiSummaryInfoPersist",
                                    "MsiSetExternalUIRecord",
                                    "MsiGetMode",
                                    "MsiCloseAllHandles"};
static H addresses[COUNT(names)];
static D ids[COUNT(names)];
void start(void) {
    D record = MsiCreateRecord(0);
    CHECK(record && !MsiCloseHandle(record), 10);
    H dll = GetModuleHandleW(L"msi.dll");
    CHECK(dll, 11);
    for (D i = 0; i < COUNT(names); i++)
        addresses[i] = GetProcAddress(dll, names[i]);
    for (D slot = 1; slot <= 512; slot++) {
        H f = GetProcAddress(dll, (const char *)(Q)slot);
        if (f)
            for (D i = 0; i < COUNT(names); i++)
                if (f == addresses[i])
                    ids[i] = ids[i] ? 65535 : slot;
    }
    for (D i = 0; i < COUNT(names); i++)
        note(ids[i]);
    finish();
}

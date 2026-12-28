#include "../msirec/api.h"
API Q CreateFileW(const W *, D, D, void *, D, D, Q);
API int WriteFile(Q, const void *, D, D *, void *);
API int CloseHandle(Q);
API int DeleteFileW(const W *);
API D MsiOpenDatabaseW(const W *, const W *, D *);
API D MsiOpenDatabaseA(const char *, const char *, D *);
API int MsiGetDatabaseState(D);
API int MsiDatabaseIsTablePersistentW(D, const W *);
API int MsiDatabaseIsTablePersistentA(D, const char *);
API D MsiDatabaseGetPrimaryKeysW(D, const W *, D *);
API D MsiDatabaseGetPrimaryKeysA(D, const char *, D *);
API D MsiDatabaseOpenViewW(D, const W *, D *);
API D MsiDatabaseOpenViewA(D, const char *, D *);
API D MsiViewGetColumnInfo(D, int, D *);
API D MsiViewExecute(D, D);
API D MsiViewFetch(D, D *);
API D MsiViewClose(D);
static int match(D handle, D field, const W *value) {
    W out[128];
    D n = 128;
    if (MsiRecordGetStringW(handle, field, out, &n) || n >= 128 || out[n])
        return 0;
    return same(out, value);
}

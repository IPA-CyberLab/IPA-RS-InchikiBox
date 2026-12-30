// MSIHANDLE is a DWORD on both PE targets.
API D CoInitializeEx(H, D);
API void CoUninitialize(void);
API D MsiOpenProductA(const char *, D *);
API D MsiOpenProductW(const W *, D *);
API D MsiGetProductPropertyA(D, const char *, char *, D *);
API D MsiGetProductPropertyW(D, const W *, W *, D *);
API D MsiCloseHandle(D);

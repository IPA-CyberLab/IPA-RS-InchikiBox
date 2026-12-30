// Win64 MSI uses DWORDs for indices, lengths, states and contexts.
API D MsiEnumFeaturesW(const W *, D, W *, W *);
API D MsiEnumFeaturesA(const char *, D, char *, char *);
API D MsiEnumClientsW(const W *, D, W *);
API D MsiEnumClientsA(const char *, D, char *);
API D MsiGetProductCodeW(const W *, W *);
API D MsiGetProductCodeA(const char *, char *);
API int MsiLocateComponentW(const W *, W *, D *);
API int MsiLocateComponentA(const char *, char *, D *);
API int MsiGetComponentPathExW(const W *, const W *, const W *, D, W *, D *);
API int MsiGetComponentPathExA(const char *, const char *, const char *, D, char *, D *);
API D MsiQueryComponentStateW(const W *, const W *, D, const W *, int *);
API D MsiQueryComponentStateA(const char *, const char *, D, const char *, int *);
API D MsiQueryFeatureStateExW(const W *, const W *, D, const W *, int *);
API D MsiQueryFeatureStateExA(const char *, const char *, D, const char *, int *);
API D MsiGetProductInfoExW(const W *, const W *, D, const W *, W *, D *);
API D MsiGetProductInfoExA(const char *, const char *, D, const char *, char *, D *);

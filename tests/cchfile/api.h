#include "../longfile/api.h"
API U PathCchAddBackslash(W *, Q);
API U PathCchAddBackslashEx(W *, Q, W **, Q *);
API U PathCchRemoveBackslash(W *, Q);
API U PathCchRemoveBackslashEx(W *, Q, W **, Q *);
API U PathCchFindExtension(const W *, Q, const W **);
API U PathCchAddExtension(W *, Q, const W *);
API U PathCchRemoveExtension(W *, Q);
API U PathCchRenameExtension(W *, Q, const W *);
API int PathCchIsRoot(const W *);
API U PathCchSkipRoot(const W *, const W **);
API U PathCchStripPrefix(W *, Q);
API U PathCchStripToRoot(W *, Q);
API U PathCchRemoveFileSpec(W *, Q);
API int PathIsUNCEx(const W *, const W **);

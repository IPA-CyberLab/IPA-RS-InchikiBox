// Calls from our PE images only. All output buffers have MAX_PATH elements.
#include "../longfile/api.h"
#define SHELL_DECLS(T, S)                                                                          \
    API int PathFileExists##S(const T *);                                                          \
    API int PathIsDirectory##S(const T *);                                                         \
    API int PathIsDirectoryEmpty##S(const T *);                                                    \
    API const T *PathFindExtension##S(const T *);                                                  \
    API const T *PathFindFileName##S(const T *);                                                   \
    API void PathRemoveExtension##S(T *);                                                          \
    API int PathRenameExtension##S(T *, const T *);                                                \
    API int PathAddExtension##S(T *, const T *);                                                   \
    API int PathIsRelative##S(const T *);                                                          \
    API int PathIsFileSpec##S(const T *);                                                          \
    API int PathGetDriveNumber##S(const T *);                                                      \
    API void PathStripPath##S(T *);                                                                \
    API int PathRemoveFileSpec##S(T *);                                                            \
    API T *PathAddBackslash##S(T *);                                                               \
    API T *PathRemoveBackslash##S(T *);                                                            \
    API int PathIsRoot##S(const T *);                                                              \
    API T *PathCombine##S(T *, const T *, const T *);                                              \
    API int PathAppend##S(T *, const T *);                                                         \
    API int PathCanonicalize##S(T *, const T *);                                                   \
    API int PathQuoteSpaces##S(T *);                                                               \
    API int PathUnquoteSpaces##S(T *);                                                             \
    API int PathMatchSpec##S(const T *, const T *);                                                \
    API int PathIsUNC##S(const T *);                                                               \
    API int PathIsSameRoot##S(const T *, const T *);                                               \
    API int PathIsPrefix##S(const T *, const T *);                                                 \
    API int PathCommonPrefix##S(const T *, const T *, T *);                                        \
    API const T *PathSkipRoot##S(const T *);                                                       \
    API int PathStripToRoot##S(T *);                                                               \
    API const T *PathGetArgs##S(const T *);                                                        \
    API void PathRemoveArgs##S(T *);                                                               \
    API void PathRemoveBlanks##S(T *);                                                             \
    API const T *PathFindNextComponent##S(const T *);
SHELL_DECLS(W, W)
SHELL_DECLS(char, A)
#undef SHELL_DECLS

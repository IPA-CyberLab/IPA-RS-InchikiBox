#include "../ucrtdll/api.h"
typedef int (*Compare)(const void *, const void *);
typedef int (*CompareS)(H, const void *, const void *);
API void qsort(H, Q, Q, Compare);
API void qsort_s(H, Q, Q, CompareS, H);
API H bsearch(const void *, const void *, Q, Q, Compare);
API H bsearch_s(const void *, const void *, Q, Q, CompareS, H);
API int *_errno(void);

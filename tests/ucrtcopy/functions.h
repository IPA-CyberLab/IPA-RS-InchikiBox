// Length arguments to the wide calls count 16-bit elements.
#include "../ucrtdll/api.h"
API int *_errno(void);
API int memcpy_s(H, Q, const void *, Q);
API int memmove_s(H, Q, const void *, Q);
API int wmemcpy_s(W *, Q, const W *, Q);
API int wmemmove_s(W *, Q, const W *, Q);
#define COPY(P, T)                                                                                 \
    API int P##cpy_s(T *, Q, const T *);                                                           \
    API int P##cat_s(T *, Q, const T *);                                                           \
    API int P##ncpy_s(T *, Q, const T *, Q);                                                       \
    API int P##ncat_s(T *, Q, const T *, Q)
COPY(str, char);
COPY(wcs, W);

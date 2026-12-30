#include "../poolwork/api.h"
typedef void (*Notify)(H, unsigned char);
API int RegisterWaitForSingleObject(H *, H, Notify, H, U, U);
API H RegisterWaitForSingleObjectEx(H, Notify, H, U, U);
API int UnregisterWait(H);
API int UnregisterWaitEx(H, H);
#define JOIN ((H) ~(Q)0)
enum { Once = 8 };

// Only in-process callbacks and unnamed synchronization objects.
#include "../apcqueue/api.h"
#define CALLBACK __attribute__((aligned(16)))
typedef void (*Work)(H, H, H);
typedef void (*Simple)(H, H);
API int QueueUserWorkItem(U (*)(H), H, U);
API int TrySubmitThreadpoolCallback(Simple, H, H);
API H CreateThreadpoolWork(Work, H, H);
API void SubmitThreadpoolWork(H);
API void WaitForThreadpoolWorkCallbacks(H, int);
API void CloseThreadpoolWork(H);
API void SetEventWhenCallbackReturns(H, H);
API void ReleaseMutexWhenCallbackReturns(H, H);
API void ReleaseSemaphoreWhenCallbackReturns(H, H, U);
API void LeaveCriticalSectionWhenCallbackReturns(H, H);
API void DisassociateCurrentThreadFromCallback(H);
API H CreateMutexW(H, int, const unsigned short *);
API int ReleaseMutex(H);
API H CreateSemaphoreW(H, int, int, const unsigned short *);
API void InitializeCriticalSection(H);
API void EnterCriticalSection(H);
API int TryEnterCriticalSection(H);
API void LeaveCriticalSection(H);
API void DeleteCriticalSection(H);

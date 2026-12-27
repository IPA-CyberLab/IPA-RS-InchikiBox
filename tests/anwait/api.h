// These PEs open the same local named pipe via Win32. Only transfers use
// the NT ABI. The status block and completion context have distinct storage.
#include "../aqopen/api.h"
typedef struct {
    U status, pad;
    Q count;
} PipeIo;
typedef void (*Notify)(H, PipeIo *, U);
_Static_assert(sizeof(PipeIo) == 16 && __builtin_offsetof(PipeIo, count) == 8, "IO_STATUS_BLOCK");
API U NtReadFile(H, H, Notify, H, PipeIo *, void *, U, const Q *, const U *);
API U NtWriteFile(H, H, Notify, H, PipeIo *, const void *, U, const Q *, const U *);
static PipeIo state;
static inline void prepare(void) {
    state = (PipeIo){0x12345678, 0x22113344, 0x665544332211ull};
    SetLastError(0xaabb);
}
static inline void state_record(void) {
    note(state.status);
    note(state.pad);
    wide(state.count);
}
static inline void returned(U result) {
    note(result);
    note(GetLastError());
    state_record();
}
static inline void awaited_pipe(H h) {
    note(WaitForSingleObject(h, 1200));
    state_record();
}
static inline void __attribute__((aligned(16))) complete_native(H token, PipeIo *iosb, U reserved) {
    note(token == &get);
    note(iosb == &state);
    note(!reserved);
    note(issuer == GetCurrentThreadId());
    state_record();
    calls++;
}
static inline void native_end(H event) {
    sent();
    if (event)
        drop(event);
    close_pair();
}

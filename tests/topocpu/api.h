#include "../classes/api.h"
typedef unsigned char B;
typedef struct {
    W group;
    B number, reserved;
} Processor;
typedef struct {
    Word mask;
    W group, reserved[3];
} Affinity;
typedef struct {
    Word mask;
    U kind, pad;
    Word detail[2];
} Logical;
typedef struct {
    U kind, size;
} Relation;
_Static_assert(sizeof(Affinity) == 16 && sizeof(Logical) == 32 && sizeof(Processor) == 4, "LLP64");
API int GetLogicalProcessorInformationEx(U, void *, U *);
API int GetLogicalProcessorInformation(Logical *, U *);
API void GetCurrentProcessorNumberEx(Processor *);
API U GetActiveProcessorCount(W);
API W GetActiveProcessorGroupCount(void);
API int GetProcessGroupAffinity(H, W *, W *);
API int GetThreadGroupAffinity(H, Affinity *);
API int GetNumaHighestNodeNumber(U *);
API int GetNumaProcessorNode(B, B *);
API int GetNumaProcessorNodeEx(const Processor *, W *);
API int GetNumaNodeProcessorMask(B, Word *);
API int GetNumaNodeProcessorMaskEx(W, Affinity *);
API H GetProcAddress(H, const char *);
typedef int (*Masks)(W, Affinity *, W, W *);
static inline int covers(Affinity mask, Processor cpu) {
    return mask.group == cpu.group && cpu.number < 64 && (mask.mask >> cpu.number & 1);
}

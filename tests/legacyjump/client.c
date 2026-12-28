// The same-frame transfer must skip code between the call and the
// continuation, with no second return through the import gateway.
#include "../msipkg/output.h"
typedef __declspec(align(16)) struct {
#ifdef __aarch64__
    B prefix[256];
    Q sp, pc;
    B tail[640];
#else
    B prefix[152];
    Q sp;
    B saved[88];
    Q pc;
    B tail[976];
#endif
} Frame;
API void RtlCaptureContext(Frame *);
API D *RtlLookupFunctionEntry(Q, Q *, void *);
API void *RtlVirtualUnwind(D, Q, Q, D *, Frame *, void **, Q *, void *);
API void RtlUnwind(Q, Q, void *, Q);
static Frame captured;
static volatile D phase;
void start(void) {
    RtlCaptureContext(&captured);
    if (!phase) {
        Q target = captured.pc, frame = 0, base = 0;
        D *row = RtlLookupFunctionEntry(target, &base, 0);
        void *data = 0;
        CHECK(row && base && !RtlVirtualUnwind(0, base, target, row, &captured, &data, &frame, 0),
              50);
        phase = 1;
        if (private_profile())
            frame = 1;
        RtlUnwind(frame, target, 0, 29);
        ExitProcess(51);
    }
    CHECK(phase == 1, 52);
    append("frame=1");
    finish(0);
}

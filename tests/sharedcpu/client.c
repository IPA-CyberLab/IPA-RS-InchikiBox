// Compare our own process's read-only feature flags to the public API.
// Do not read other shared fields or report host-specific masks.
#include "../msipkg/output.h"
typedef struct {
    Q base, allocation;
    D initial, partition;
    Q bytes;
    D state, protect, type, padding;
} Region;
API Q VirtualQuery(const void *, Region *, Q);
API int IsProcessorFeaturePresent(D);
void start(void) {
    const volatile B *feature = (const volatile B *)0x7ffe0274;
    Region q;
    CHECK(VirtualQuery((const void *)feature, &q, sizeof q) == sizeof q, 1);
    CHECK(q.base == 0x7ffe0000 && q.state == 0x1000 && q.protect == 2 && q.bytes >= 4096, 2);
    D mismatch = 0;
    for (D i = 0; i < 64; ++i)
        mismatch += !!feature[i] != !!IsProcessorFeaturePresent(i);
    append("flags=64 diff=");
    number(mismatch);
    append(" lse=");
    number(!!feature[34]);
    append(" size=");
    number((D)q.bytes);
    append(" kind=");
    number(q.type);
    append(" initial=");
    number(q.initial);
    finish(0);
}

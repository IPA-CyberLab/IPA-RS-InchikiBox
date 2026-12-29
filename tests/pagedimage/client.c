// One read-only payload, code before/within/beyond the gap, and a large
// zero tail. Neither the declared virtual sizes nor the RVAs can shrink.
#include "../msipkg/output.h"
enum { MiB = 1024 * 1024, Data = 19 * MiB };
extern const volatile B payload[Data];
static const volatile B *volatile end = payload + Data - 1;
static volatile B zeros[31 * MiB];
extern D before(void), inside(void), far_inside(void), last(void);
API Q VirtualQuery(const void *, void *, Q);
void start(void) {
    CHECK(end == payload + Data - 1 && *end == 93 && payload[0] == 23, 10);
    CHECK(!zeros[0] && !zeros[sizeof zeros - 1], 11);
    CHECK((Q)before < (Q)inside && (Q)inside < (Q)far_inside && (Q)far_inside < (Q)last, 12);
    Q v[6];
    CHECK(VirtualQuery(inside, v, sizeof v) == sizeof v && (v[4] >> 32) == 0x20, 13);
    zeros[0] = *end;
    zeros[sizeof zeros - 1] = payload[0];
    CHECK(before() == 11 && inside() == 23 && far_inside() == 47 && last() == 63, 14);
    CHECK(inside() == zeros[sizeof zeros - 1] && zeros[0] == 93, 15);
    append("paged ");
    number(before() + inside() + far_inside() + last());
    finish(0);
}

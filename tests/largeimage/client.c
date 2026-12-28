// A large read-only payload after a zero-filled writable section. Exercise
// execution and protection queries beyond the ordinary dense image limit.
#include "../msipkg/output.h"
API Q VirtualQuery(const void *, void *, Q);
API Q GetModuleHandleW(const W *);
enum { MiB = 1024 * 1024, Dense = 17 * MiB + 128 * 1024, Empty = 32 * MiB };
extern const volatile B payload[Dense];
static volatile B workspace[Empty];
static volatile B *volatile item = workspace + 7 * MiB + 17;
static const volatile B *volatile last = payload + Dense - 1;
__declspec(code_seg(".zlate")) __declspec(noinline) static D add(D a, D b) {
    return 3 * a + b;
}
typedef D (*Add)(D, D);
static Add volatile late = add;
static void query(Q p, D protection) {
    Q q[6];
    CHECK(VirtualQuery((void *)p, q, sizeof q) == sizeof q, 18);
    CHECK(q[1] == GetModuleHandleW(0) && q[0] <= p && p - q[0] < q[3], 19);
    CHECK((D)q[4] == 0x1000 && (q[4] >> 32) == protection && (D)q[5] == 0x1000000, 20);
}
void start(void) {
    CHECK(item == workspace + 7 * MiB + 17 && last == payload + Dense - 1 && late == add, 10);
    CHECK((Q)payload > (Q)&workspace[Empty - 1] && (Q)late > (Q)last, 11);
    CHECK(!workspace[0] && !*item && !workspace[Empty - 1], 12);
    CHECK(payload[0] == 17 && payload[8 * MiB - 1] == 49 && payload[8 * MiB] == 213, 13);
    CHECK(payload[16 * MiB] == 77 && !payload[16 * MiB + 1] && *last == 31, 14);
    *item = payload[0];
    workspace[Empty - 1] = *last;
    query((Q)item, 4);
    query((Q)last, 2);
    query((Q)late, 32);
    D result = late(*item, workspace[Empty - 1]);
    CHECK(result == 82, 15);
    append("dense=");
    number(sizeof payload);
    append(" zero=");
    number(sizeof workspace);
    append(" call=");
    number(result);
    finish(0);
}

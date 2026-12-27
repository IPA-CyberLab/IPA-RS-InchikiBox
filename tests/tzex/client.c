#include "../tzseason/api.h"
// Compare classic and Ex handling of the spring gap and autumn overlap.
// No key is specified for the explicit static rules.
static const Dynamic rule = {
    {300, {0}, {0, 11, 0, 1, 2, 0, 0, 0}, 0, {0}, {0, 3, 0, 2, 2, 0, 0, 0}, -60}, {0}, 0};
static const Dynamic japan = {.key = L"Tokyo Standard Time"};
static void check(const Dynamic *zone, int reverse, Date in) {
    Date out = {0};
    int ok = reverse ? TzSpecificLocalTimeToSystemTimeEx(zone, &in, &out)
                     : SystemTimeToTzSpecificLocalTimeEx(zone, &in, &out);
    record(ok, &out);
}
void start(void) {
    Date d = {2024, 3, 3, 10, 6, 59, 59, 999};
    check(&rule, 0, d);
    d = (Date){2024, 3, 3, 10, 7, 0, 0, 0};
    check(&rule, 0, d);
    d = (Date){2024, 11, 3, 3, 5, 59, 59, 999};
    check(&rule, 0, d);
    d = (Date){2024, 11, 3, 3, 6, 0, 0, 0};
    check(&rule, 0, d);
    for (U i = 0; i < 8; ++i) {
        d = (Date){2024, 3, 3, 10, i / 2, (i & 1) * 30, 29, 123};
        check(&rule, 1, d);
        d.month = 11;
        d.day = 3;
        check(&rule, 1, d);
    }
    d = (Date){2019, 4, 6, 30, 15, 4, 3, 17};
    check(&japan, 0, d);
    d = (Date){2024, 3, 6, 1, 0, 0, 0, 0};
    check(&japan, 1, d);
    d = (Date){2026, 1, 1, 1, 0, 0, 3, 506};
    Date mid, out;
    CHECK(SystemTimeToTzSpecificLocalTimeEx(0, &d, &mid), 21);
    CHECK(TzSpecificLocalTimeToSystemTimeEx(0, &mid, &out), 22);
    record(1, &out);
    done();
}

// Normalize the current zone by checking its own rules and field widths.
// Never assume the comparison machine has its clock set to Tokyo.
#include "../tzseason/api.h"
static struct {
    Zone info;
    U canary;
} current_rule, annual, local, japan;
static struct {
    Dynamic info;
    U canary;
} active;
static const Dynamic request = {.key = L"Tokyo Standard Time"};
static int same_name(const W *x, const W *y) {
    for (U i = 0; i < 32 && x[i] == y[i]; ++i)
        if (!x[i])
            return 1;
    return 0;
}
static int alike(const Zone *a, const Zone *b) {
    return a->bias == b->bias && a->winter.month == b->winter.month &&
           a->summer.month == b->summer.month && a->winter_bias == b->winter_bias &&
           a->summer_bias == b->summer_bias;
}
static void tokyo(const Zone *z) {
    note(z->bias == -540);
    note(z->winter.month);
    note(z->summer.month);
    note(z->winter_bias);
    note(z->summer_bias);
    note(z->standard[0] != 0);
    note(z->daylight[0] != 0);
    at(z, 0, 20190430, 150000, 75);
    at(z, 1, 20240301, 125, 19);
}
void start(void) {
    current_rule.canary = annual.canary = local.canary = active.canary = japan.canary = MARK;
    U id = GetTimeZoneInformation(&current_rule.info);
    U dyn = GetDynamicTimeZoneInformation(&active.info);
    CHECK(id != ~0u && dyn != ~0u, 11);
    note(id == dyn);
    note(alike(&current_rule.info, &active.info.fixed));
    note(same_name(current_rule.info.standard, active.info.fixed.standard));
    note(same_name(current_rule.info.daylight, active.info.fixed.daylight));
    note(active.info.key[0] != 0);
    note(GetTimeZoneInformationForYear(2026, &active.info, &annual.info));
    note(GetTimeZoneInformationForYear(2026, 0, &local.info));
    note(alike(&annual.info, &local.info));
    note(GetTimeZoneInformationForYear(2026, &request, &japan.info));
    tokyo(&japan.info);
    note(current_rule.canary == MARK && annual.canary == MARK && local.canary == MARK &&
         active.canary == MARK && japan.canary == MARK);
    if (GetUserDefaultUILanguage() == 0x411 && same_name(active.info.key, request.key)) {
        CHECK(alike(&current_rule.info, &japan.info), 12);
        CHECK(id == 0 && same_name(current_rule.info.standard, L"東京 (標準時)"), 13);
        CHECK(same_name(current_rule.info.daylight, L"東京 (夏時間)"), 14);
    }
    done();
}

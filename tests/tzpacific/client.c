// Use a real zone key with DST. The comparison machine itself may be UTC.
#include "../tzseason/api.h"
static const Dynamic pacific = {.key = L"Pacific Standard Time"};
static void convert(int reverse, Date in) {
    Date out = {0};
    int ok = reverse ? TzSpecificLocalTimeToSystemTimeEx(&pacific, &in, &out)
                     : SystemTimeToTzSpecificLocalTimeEx(&pacific, &in, &out);
    record(ok, &out);
}
void start(void) {
    static Zone info;
    note(GetTimeZoneInformationForYear(2024, &pacific, &info));
    note(info.bias);
    note(info.winter.year);
    note(info.winter.month);
    note(info.winter.weekday);
    note(info.winter.day);
    note(info.winter.hour);
    note(info.winter_bias);
    note(info.summer.year);
    note(info.summer.month);
    note(info.summer.weekday);
    note(info.summer.day);
    note(info.summer.hour);
    note(info.summer_bias);
    convert(0, (Date){2024, 3, 0, 10, 9, 59, 59, 999});
    convert(0, (Date){2024, 3, 0, 10, 10, 0, 0, 0});
    convert(0, (Date){2024, 11, 0, 3, 8, 59, 59, 999});
    convert(0, (Date){2024, 11, 0, 3, 9, 0, 0, 0});
    for (U i = 0; i < 8; ++i) {
        Date d = {2024, 3, 0, 10, i / 2, (i & 1) * 30, 31, 505};
        convert(1, d);
        d.month = 11;
        d.day = 3;
        convert(1, d);
    }
    convert(0, (Date){2026, 1, 0, 1, 0, 12, 35, 907});
    convert(1, (Date){2025, 12, 0, 31, 22, 0, 0, 0});
    convert(0, (Date){2025, 3, 0, 9, 10, 0, 0, 0});
    convert(0, (Date){2026, 11, 0, 1, 9, 0, 0, 0});
    convert(0, (Date){2007, 3, 0, 11, 10, 0, 0, 0});
    done();
}

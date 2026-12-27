#include "../src/linux.h"
#include "../src/bytes.h"
static _Noreturn void fail(const char *s, u64 n) {
    (void)s;
    (void)n;
    quit(254);
}
#include "../src/memory.h"
#include "../src/nt.h"
#include "../src/apis.h"
#include "../src/session.h"
static u64 session_start, utc;
static u64 rpc(Message *m) {
    if (m->op != FileTimeNow)
        quit(253);
    return utc;
}
#include "../src/clock.h"
#include "../src/nls.h"
#include "../src/calendar.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(1 + __LINE__ % 250);                                                              \
    } while (0)
#define TIME(api, ...) clock_api(Api##api, (u64[]){__VA_ARGS__, 0, 0})
static void pictures(void) {
    u64 out = STACK + 1024, format = STACK + 512;
    u64 args[] = {0, 0, STACK, format, out, 32, 0};
    Civil first = {2019, 5, 1, 1, 1, 2, 3, 4};
    write_civil(STACK, first);
    static const u16 example[] = u"M'月'd'日' dddd";
    memcpy(access_at(format, sizeof example, W), example, sizeof example);
    CHECK(calendar_api(ApiGetDateFormatEx, args) == 9);
    CHECK(load(out, 8) == 0x65e5003167080035ul);
    CHECK(load(out + 10, 8) == 0x65e566dc6c34ul);
    args[5] = 0;
    save(out, 2, 0x7777);
    CHECK(calendar_api(ApiGetDateFormatEx, args) == 9 && load(out, 2) == 0x7777);
    args[5] = 8;
    CHECK(!calendar_api(ApiGetDateFormatEx, args) && last_error == 122 && load(out, 2) == 0x7777);
    args[5] = 32;
    args[6] = STACK;
    CHECK(!calendar_api(ApiGetDateFormatEx, args) && last_error == 87);
    args[6] = 0;
    args[0] = out;
    CHECK(!calendar_api(ApiGetDateFormatEx, args) && last_error == 87);
    args[0] = 0;
    for (unsigned i = 0; i <= PictureLimit; i++)
        save(format + 2 * i, 2, 'g');
    CHECK(!calendar_api(ApiGetDateFormatEx, args) && last_error == 87);
    args[3] = args[2] = 0;
    utc = file_ticks((Civil){2019, 4, 2, 30, 15, 0, 0, 0});
    args[1] = 6;
    CHECK(calendar_api(ApiGetDateFormatEx, args) == 9 && load(out, 8) == 0x5e745143548c4ee4ul);
    CHECK(calendar_api(ApiGetLocaleInfoEx, (u64[]){0, 0x20001009, out, 2}) == 2 &&
          load(out, 4) == 1);
    CHECK(!calendar_api(ApiGetLocaleInfoEx, (u64[]){0, 0x20001009, out, 1}) && last_error == 122);
    CHECK(!calendar_api(ApiGetLocaleInfoEx, (u64[]){0, 0x20000079, out, 2}) && last_error == 1004);
    static const u16 script[] = u"ja-Jpan-JP";
    memcpy(access_at(format, sizeof script, W), script, sizeof script);
    CHECK(calendar_api(ApiGetLocaleInfoEx, (u64[]){format, 0x5c, out, 32}) == 11);
    CHECK(load(out + 6, 8) == 0x006e00610070004aul);
}
static void transitions(void) {
    // Expect all 168,000 relative-date combinations over one Gregorian
    // cycle. Walk actual weekdays without reusing zone_transition's formula.
    unsigned day = 6; // Saturday, 2000-01-01
    for (unsigned year = 2000; year < 2400; ++year)
        for (unsigned month = 1; month <= 12; ++month) {
            unsigned count[7] = {0}, nth[7][5];
            for (unsigned d = 1; d <= month_days(year, month); ++d) {
                nth[day][count[day]++] = d;
                day = (day + 1) % 7;
            }
            for (unsigned w = 0; w < 7; ++w)
                for (unsigned k = 0; k < 5; ++k) {
                    Civil r = {0, month, w, k + 1, 23, 11, 42, 570};
                    Civil q = zone_transition(r, year);
                    CHECK(q.year == year && q.month == month && q.weekday == w);
                    CHECK(q.day == nth[w][k < count[w] ? k : count[w] - 1]);
                    CHECK(q.hour == 23 && q.minute == 11 && q.second == 42 && q.ms == 570);
                }
        }
    CHECK(day == 6);
}
static void zones(void) {
    const u64 p = STACK + 2048, q = p + 512;
    save(p + 432, 4, 0x11aa2200);
    save(q + 172, 4, 0xff556600);
    CHECK(TIME(GetDynamicTimeZoneInformation, p) == 0);
    CHECK(load(p + 432, 4) == 0x11aa2200);
    CHECK((int)load(p + 168, 4) == -60);
    CHECK((int)load(p, 4) == -540 && load(p + 4, 2) == 0x6771 && load(p + 6, 2) == 0x4eac);
    CHECK(!load(p + 70, 2) && !load(p + 154, 2) && !load(p + 428, 1));
    CHECK(load(p + 172, 2) == 'T' && load(p + 210, 2) == 0);
    CHECK(TIME(GetTimeZoneInformation, q) == 0 && load(q + 172, 4) == 0xff556600);
    save(p + 172, 2, 't');
    CHECK(TIME(GetTimeZoneInformationForYear, 2026, p, q));
    for (unsigned i = 0; i < ZoneBytes; ++i)
        CHECK(load(q + i, 1) == load(p + i, 1));
    save(p + 172, 2, 'Z');
    save(q, 4, 42);
    CHECK(!TIME(GetTimeZoneInformationForYear, 2026, p, q) && last_error == 50 && load(q, 4) == 42);
    CHECK(!TIME(GetTimeZoneInformationForYear, 1600, 0, q) && last_error == 87);
    CHECK(TIME(GetTimeZoneInformation, 0) == 0xffffffffu && last_error == 87);
    write_civil(STACK, (Civil){2024, 3, 0, 10, 2, 30, 0, 55});
    CHECK(!TIME(TzSpecificLocalTimeToSystemTimeEx, p, STACK, q) && last_error == 50 &&
          load(q, 4) == 42);
    memset(access_at(p, DynamicBytes, W), 0, DynamicBytes);
    save(p, 4, 300);
    write_civil(p + 68, (Civil){0, 11, 0, 1, 2, 0, 0, 0});
    write_civil(p + 152, (Civil){0, 3, 0, 2, 2, 0, 0, 0});
    save(p + 168, 4, (u32)-60);
    CHECK(TIME(TzSpecificLocalTimeToSystemTime, p, STACK, q));
    CHECK(read_civil(q).hour == 6 && read_civil(q).minute == 30 && read_civil(q).ms == 55);
    CHECK(!TIME(TzSpecificLocalTimeToSystemTimeEx, p, STACK, q) && last_error == 2 &&
          read_civil(q).hour == 6);
    save(p + ZoneDisabled, 1, 1);
    CHECK(!TIME(TzSpecificLocalTimeToSystemTimeEx, p, STACK, q) && last_error == 2);
    const u16 key[] = u"Pacific Standard Time";
    memcpy(access_at(p + 172, sizeof key, W), key, sizeof key);
    CHECK(!TIME(GetTimeZoneInformationForYear, 2006, p, q) && last_error == 50);
    CHECK(TIME(GetTimeZoneInformationForYear, 2007, p, q));
    CHECK(load(q, 4) == 480 && load(q + 70, 2) == 11 && load(q + 154, 2) == 3);
    CHECK(TIME(TzSpecificLocalTimeToSystemTimeEx, p, STACK, q));
    CHECK(read_civil(q).hour == 10 && read_civil(q).minute == 30 && read_civil(q).ms == 55);
    write_civil(STACK, (Civil){2024, 11, 0, 3, 1, 30, 0, 55});
    CHECK(TIME(TzSpecificLocalTimeToSystemTime, p, STACK, q) && read_civil(q).hour == 5);
    CHECK(TIME(TzSpecificLocalTimeToSystemTimeEx, p, STACK, q) && read_civil(q).hour == 8);
    save(p + 152 + 6, 2, 6); // week number outside 1..5
    save(q, 4, 41);
    CHECK(!TIME(SystemTimeToTzSpecificLocalTime, p, STACK, q) && last_error == 87 &&
          load(q, 4) == 41);
    save(p + 152 + 6, 2, 1);
    save(p + 68 + 4, 2, 7);
    CHECK(!TIME(SystemTimeToTzSpecificLocalTime, p, STACK, q) && last_error == 87);
    save(p + 68 + 4, 2, 1);
    save(p + 84, 4, 0x7fffffffu);
    CHECK(!TIME(TzSpecificLocalTimeToSystemTime, p, STACK, q) && last_error == 87);
    write_civil(STACK, (Civil){1601, 1, 1, 1, 8, 59, 59, 999});
    CHECK(!TIME(TzSpecificLocalTimeToSystemTimeEx, 0, STACK, q) && last_error == 87 &&
          load(q, 4) == 41);
}
void boot(void) {
    // Advance by one calendar day without using the conversion routines.
    static const unsigned lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    u64 elapsed = 0;
    for (unsigned year = 1601; year <= 30827; year++)
        for (unsigned month = 1; month <= 12; month++) {
            unsigned end = lengths[month - 1] +
                           (month == 2 && year % 4 == 0 && (year % 100 || year % 400 == 0));
            for (unsigned day = 1; day <= end; day++) {
                Civil stamp = civil_time(elapsed + TICKS_PER_DAY - 1);
                CHECK(stamp.year == year && stamp.month == month && stamp.day == day);
                CHECK(stamp.weekday == (elapsed / TICKS_PER_DAY + 1) % 7);
                CHECK(stamp.hour == 23 && stamp.minute == 59 && stamp.second == 59 &&
                      stamp.ms == 999);
                CHECK(file_ticks(stamp) == elapsed + TICKS_PER_DAY - 10000);
                elapsed += TICKS_PER_DAY;
            }
        }
    Civil boundary = civil_time((1ul << 63) - 1);
    CHECK(boundary.year == 30828 && boundary.month == 9 && boundary.day == 14);
    utc = 116444736000000000ul;
    CHECK(!TIME(GetSystemTime, STACK));
    Civil d = read_civil(STACK);
    CHECK(d.year == 1970 && d.month == 1 && d.day == 1 && d.weekday == 4 && !d.hour);
    CHECK(!TIME(GetLocalTime, STACK + 16) && read_civil(STACK + 16).hour == 9);
    save(STACK, 8, utc);
    CHECK(TIME(FileTimeToLocalFileTime, STACK, STACK + 8) &&
          load(STACK + 8, 8) == utc + JST_OFFSET);
    CHECK(TIME(LocalFileTimeToFileTime, STACK + 8, STACK + 16) && load(STACK + 16, 8) == utc);
    CHECK(TIME(CompareFileTime, STACK, STACK + 8) == 0xffffffffu);
    CHECK(!TIME(CompareFileTime, STACK, STACK + 16));
    save(STACK, 8, 0);
    CHECK(!TIME(LocalFileTimeToFileTime, STACK, STACK + 16) && last_error == 87 &&
          load(STACK + 16, 8) == utc);
    save(STACK, 8, 1ul << 63);
    CHECK(!TIME(FileTimeToSystemTime, STACK, STACK + 16) && last_error == 87);
    d = (Civil){2019, 4, 0, 30, 15, 0, 0, 0};
    write_civil(STACK, d);
    CHECK(TIME(SystemTimeToTzSpecificLocalTime, 0, STACK, STACK + 16));
    d = read_civil(STACK + 16);
    CHECK(d.year == 2019 && d.month == 5 && d.day == 1 && d.hour == 0 && d.weekday == 3);
    CHECK(TIME(TzSpecificLocalTimeToSystemTime, 0, STACK + 16, STACK + 32));
    CHECK(read_civil(STACK + 32).day == 30 && read_civil(STACK + 32).hour == 15);
    save(STACK + 64, 4, 330);
    CHECK(TIME(SystemTimeToTzSpecificLocalTime, STACK + 64, STACK, STACK + 16));
    d = read_civil(STACK + 16);
    CHECK(d.hour == 9 && d.minute == 30);
    save(STACK + 64 + 70, 2, 10);
    CHECK(!TIME(SystemTimeToTzSpecificLocalTime, STACK + 64, STACK, STACK + 16) &&
          last_error == 50);
    transitions();
    zones();
    pictures();
    quit(0);
}

// Explicit Windows layouts. Never consult the host's local time library.
#include "../classes/api.h"
typedef struct {
    W year, month, weekday, day, hour, minute, second, ms;
} Date;
typedef struct {
    int bias;
    W standard[32];
    Date winter;
    int winter_bias;
    W daylight[32];
    Date summer;
    int summer_bias;
} Zone;
typedef struct {
    Zone fixed;
    W key[128];
    unsigned char disabled;
} Dynamic;
_Static_assert(sizeof(Date) == 16 && sizeof(Zone) == 172 && sizeof(Dynamic) == 432,
               "Windows time zone layouts");
API W GetUserDefaultUILanguage(void);
API U GetTimeZoneInformation(Zone *);
API U GetDynamicTimeZoneInformation(Dynamic *);
API int GetTimeZoneInformationForYear(W, const Dynamic *, Zone *);
API int SystemTimeToTzSpecificLocalTime(const Zone *, const Date *, Date *);
API int TzSpecificLocalTimeToSystemTime(const Zone *, const Date *, Date *);
API int SystemTimeToTzSpecificLocalTimeEx(const Dynamic *, const Date *, Date *);
API int TzSpecificLocalTimeToSystemTimeEx(const Dynamic *, const Date *, Date *);
static inline void record(int result, const Date *d) {
    if (result) {
        note(d->year * 10000u + d->month * 100u + d->day);
        note(d->hour * 10000u + d->minute * 100u + d->second);
        note(d->weekday * 1000u + d->ms);
    } else {
        note(0);
        note(GetLastError());
        note(!d->year);
    }
}
static inline void at(const Zone *zone, int reverse, unsigned date, unsigned clock, unsigned ms) {
    Date in = {date / 10000,  date / 100 % 100,  6,           date % 100,
               clock / 10000, clock / 100 % 100, clock % 100, ms},
         out = {0};
    int ok = reverse ? TzSpecificLocalTimeToSystemTime(zone, &in, &out)
                     : SystemTimeToTzSpecificLocalTime(zone, &in, &out);
    record(ok, &out);
}

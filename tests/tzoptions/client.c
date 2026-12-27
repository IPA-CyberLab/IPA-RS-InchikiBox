#include "../tzseason/api.h"
// Check whether the year lookup and the Ex conversion select the same
// source when a key, bias and the disable flag are supplied together.
static Dynamic blank = {.fixed = {.bias = -210}};
static Dynamic japan = {.fixed = {.bias = -210}, .key = L"Tokyo Standard Time"};
static Dynamic other = {.fixed = {.bias = -210}, .key = L"Pacific Standard Time"};
static void query(Dynamic *z) {
    static const Date july = {2024, 7, 4, 11, 13, 42, 27, 11};
    for (U f = 0; f < 2; ++f) {
        z->disabled = (unsigned char)f;
        static Zone answers[6];
        static unsigned next;
        Zone *result = &answers[next++];
        SetLastError(MARK);
        int ok = GetTimeZoneInformationForYear(2024, z, result);
        note(ok);
        note(ok ? 0 : GetLastError());
        note(result->bias);
        note(result->winter.month);
        note(result->summer.month);
        note(result->winter_bias);
        note(result->summer_bias);
        Date dest = {0};
        ok = SystemTimeToTzSpecificLocalTimeEx(z, &july, &dest);
        record(ok, &dest);
        dest = (Date){0};
        ok = TzSpecificLocalTimeToSystemTimeEx(z, &july, &dest);
        record(ok, &dest);
    }
}
void start(void) {
    query(&blank);
    query(&japan);
    query(&other);
    done();
}

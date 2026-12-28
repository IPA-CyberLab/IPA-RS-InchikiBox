// Test the applications' pure arithmetic only. The runtime has no dependency
// on this verifier or any of the desktop programs.
#include "../src/linux.h"
#include "pocketcalc/engine.h"
#include "monthgrid/dates.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__ % 255 + 1);                                                              \
    } while (0)
static void result(const char *keys, int expected, int error) {
    Machine m = {0};
    while (*keys)
        push(&m, *keys++);
    CHECK(m.error == error);
    if (!error)
        CHECK(m.value == expected);
}
static void machines(void) {
    result("0-123=", -123, 0);
    result("123+45=", 168, 0);
    result("7S/3=", -2, 0);
    result("7/3S=", -2, 0);
    result("1/0=", 0, DivideByZero);
    result("1/0=36/7=", 5, 0);
    result("99BC2+3*5=", 25, 0);
    result("82B-9=", -1, 0);
    result("11+*6=", 66, 0);
    result("999999999+1=", 0, TooLarge);
    result("999999999S-1=", 0, TooLarge);
    result("999999999*999999999=", 0, TooLarge);
    result("9999999990", 0, TooLarge);
    result("999999999S*1S=", 999999999, 0);
    result("9999999990C4*7=", 28, 0);
    for (int a = -99; a <= 99; a++)
        for (int b = -99; b <= 99; b++) {
            for (const char *key = "+-*/"; *key; ++key) {
                Machine m = {0};
                enter(&m, a);
                push(&m, *key);
                enter(&m, b);
                push(&m, '=');
                if (*key == '/' && b == 0)
                    CHECK(m.error == DivideByZero);
                else {
                    int value = *key == '+'   ? a + b
                                : *key == '-' ? a - b
                                : *key == '*' ? a * b
                                              : a / b;
                    CHECK(!m.error && m.value == value);
                }
            }
        }
}
static void months(void) {
    // Count continuously from Monday 1900-01-01, including leap day in
    // 2000. Test every adjacent pair of dates within the supported range.
    Date d = {1900, 1, 1};
    unsigned absolute = 0;
    CHECK(!move_day(&d, -1) && !move_month(&d, -1));
    for (unsigned year = 1900; year <= 2099; year++) {
        for (unsigned month = 1; month <= 12; month++) {
            CHECK(first_column(d) == (absolute + 1) % 7);
            unsigned days =
                month == 2 ? 28 + (year != 1900 && !(year % 4)) : 30 + ((month + (month >= 8)) % 2);
            for (unsigned day = 1; day <= days; day++) {
                CHECK(d.year == year && d.month == month && d.day == day);
                absolute++;
                if (year == 2099 && month == 12 && day == 31)
                    break;
                Date prev = d;
                CHECK(move_day(&d, 1));
                Date next = d;
                CHECK(move_day(&next, -1));
                CHECK(next.year == prev.year && next.month == prev.month && next.day == prev.day);
            }
        }
    }
    CHECK(absolute == 73049 && !move_day(&d, 1) && !move_month(&d, 1));
    CHECK(d.year == 2099 && d.month == 12 && d.day == 31);
    d = (Date){2000, 1, 31};
    CHECK(move_month(&d, 1) && d.day == 29 && d.month == 2);
    CHECK(move_month(&d, 12) && d.day == 28 && d.year == 2001);
    CHECK(move_day(&d, 7) && d.month == 3 && d.day == 7);
}
void boot(void) {
    machines();
    months();
    quit(0);
}

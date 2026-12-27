#include "../tzseason/api.h"
// Nonzero standard adjustment, exact calendar dates, and a Wednesday rule.
// Values are authored for this test and do not require a time zone database.
static const Zone one = {
    120, {0}, {2024, 9, 0, 19, 3, 0, 0, 0}, 15, {0}, {2024, 2, 0, 29, 1, 0, 0, 0}, -15};
static const Zone mid = {0,  {0}, {0, 9, 3, 3, 23, 45, 0, 0}, 0, {0}, {0, 2, 3, 5, 0, 15, 0, 0},
                         -90};
static const Zone only = {-540, {0}, {0}, 15, {0}, {0}, -60};
void start(void) {
    at(&one, 0, 20240129, 120000, 747);
    at(&one, 0, 20240229, 31459, 999);
    at(&one, 0, 20240229, 31500, 0);
    at(&one, 0, 20240501, 60000, 150);
    at(&one, 0, 20240919, 44459, 999);
    at(&one, 0, 20240919, 44500, 0);
    at(&one, 0, 20241231, 235959, 4);
    at(&one, 1, 20240229, 5959, 999);
    at(&one, 1, 20240229, 10900, 25);
    at(&one, 1, 20240229, 13000, 0);
    at(&one, 1, 20240919, 24000, 50);
    at(&one, 1, 20240919, 30000, 0);
    at(&mid, 0, 20240228, 1459, 999);
    at(&mid, 0, 20240228, 1500, 0);
    at(&mid, 0, 20240918, 221459, 999);
    at(&mid, 0, 20240918, 221500, 0);
    at(&mid, 1, 20240228, 5458, 51);
    at(&mid, 1, 20240918, 224958, 51);
    at(&mid, 0, 20230222, 1459, 999);
    at(&mid, 0, 20230222, 1500, 0);
    at(&mid, 0, 21000224, 1500, 0);
    at(&mid, 0, 20000223, 1500, 0);
    at(&only, 0, 20240331, 150203, 17);
    at(&only, 1, 20240301, 90000, 99);
    at(&only, 0, 20190430, 150000, 0);
    at(&only, 1, 20260101, 0, 0);
    done();
}

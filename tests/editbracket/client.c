#include "../editdigit/breaks.h"
void start(void) {
    begin('a');
    const W *marks[] = {L"(",  L"((", L"()", L"[",  L"[(", L")", L"+", L"-",
                        L"--", L"%",  L"/",  L"\\", L"?",  L".", L"!"};
    for (D i = 0; i < COUNT(marks); i++)
        try_break('a', 4, marks[i]);
    notifications();
    done();
}

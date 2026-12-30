#include "breaks.h"
void start(void) {
    begin('7');
    for (D back = 0; back < 5; back++) {
        try_break('7', back, L"-");
        try_break('7', back, L"--");
        try_break('7', back, L"-.");
    }
    notifications();
    done();
}

#include "../topocpu/api.h"
static _Alignas(8) B bytes[32768];
static void inspect(U type) {
    U n = 0;
    OBS(GetLogicalProcessorInformationEx(type, 0, &n));
    note(!n);
    n = sizeof bytes;
    bytes[0] = 0x51;
    OBS(GetLogicalProcessorInformationEx(type, bytes, &n));
    note(n == 0);
    note(n == sizeof bytes);
    note(bytes[0] == 0x51);
}
void start(void) {
    inspect(8);
    inspect(9);
    inspect(0x3210);
    inspect(0xffff0000);
    inspect(~0u);
    done();
}

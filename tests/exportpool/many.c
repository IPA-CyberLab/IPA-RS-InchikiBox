// One DLL with 72 distinct names, addresses and results. A relocation
// in writable data lets test copies coexist at different guest bases.
static volatile unsigned correction = 9;
static volatile unsigned *volatile value = &correction;
#define EXPOSE(t, u)                                                                               \
    __declspec(dllexport) unsigned Slot##t##u(unsigned input) {                                    \
        return input + 10 * (t) + (u) + *value;                                                    \
    }
#define TEN(t)                                                                                     \
    EXPOSE(t, 0)                                                                                   \
    EXPOSE(t, 1) EXPOSE(t, 2) EXPOSE(t, 3) EXPOSE(t, 4) EXPOSE(t, 5) EXPOSE(t, 6) EXPOSE(t, 7)     \
        EXPOSE(t, 8) EXPOSE(t, 9)
TEN(0)
TEN(1)
TEN(2)
TEN(3)
TEN(4)
TEN(5)
TEN(6)
EXPOSE(7, 0)
EXPOSE(7, 1)

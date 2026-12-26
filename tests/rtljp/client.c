#define RTL_SELF
#include "../rtlstrings/api.h"
API U GetACP(void);
static B text[] = {0x93, 0xfa, 0x96, 0x7b, 0x8c, 0xea, 0xa6, 0, 'A'};
static W expected[] = L"日本語ｦ\0A";
void start(void) {
    if (GetACP() != 932)
        ExitProcess(1);
    SetLastError(0x74a9);
    for (U n = 0; n < 540; n++) {
        String b = {sizeof text, sizeof text, text}, w = {0}, copy = {0};
        if (RtlAnsiStringToUnicodeString(&w, &b, 1) || !w.data || w.len != sizeof expected - 2 ||
            w.max < sizeof expected)
            ExitProcess(2);
        for (U i = 0; i < sizeof expected / 2; i++)
            if (((W *)w.data)[i] != expected[i])
                ExitProcess(3);
        if (RtlUnicodeStringToAnsiString(&copy, &w, 1) || !copy.data || copy.len != sizeof text ||
            copy.max < sizeof text + 1)
            ExitProcess(4);
        for (U i = 0; i < sizeof text; i++)
            if (((B *)copy.data)[i] != text[i])
                ExitProcess(5);
        if (((B *)copy.data)[sizeof text])
            ExitProcess(6);
        RtlFreeUnicodeString(&w);
        RtlFreeAnsiString(&copy);
        if (copy.len || copy.max || copy.data || w.len || w.max || w.data)
            ExitProcess(7);
    }
    ExitProcess(GetLastError() == 0x74a9 ? 0 : 8);
}

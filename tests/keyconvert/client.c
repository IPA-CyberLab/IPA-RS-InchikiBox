// Check both lookup directions with only local keyboard-state arrays.
// The no-state-change flag avoids disturbing a pending character.
#include "api.h"
enum { Shift = 1, Ctrl = 2, Caps = 4 };
static H layout;
static void convert(U key, U mods) {
    static B state[256];
    state[16] = state[0xa0] = mods & Shift ? 0x80 : 0;
    state[17] = state[0xa2] = mods & Ctrl ? 0x80 : 0;
    state[20] = !!(mods & Caps);
    U scan = MapVirtualKeyExW(key, 0, layout);
    W w[3] = {35, 36, 37}, e[3] = {35, 36, 37}, a = 0x2423, b = 0x2423;
    int nw = ToUnicode(key, scan, state, w, 2, 4);
    int ne = ToUnicodeEx(key, scan, state, e, 2, 4, layout);
    int na = ToAscii(key, scan, state, &a, 0);
    int nb = ToAsciiEx(key, scan, state, &b, 0, layout);
    CHECK(w[2] == 37 && e[2] == 37, 3);
    field(scan);
    field(MapVirtualKeyExA(key, 2, layout));
    field((W)nw);
    field(w[0]);
    field(w[1]);
    field((W)na);
    field(a);
    field(nw == ne && w[0] == e[0] && w[1] == e[1] && na == nb && a == b);
}
static void reverse(W ch) {
    int expected = (W)VkKeyScanExW(ch, layout);
    field(expected);
    field(expected == (W)VkKeyScanW(ch) && expected == (W)VkKeyScanA((char)ch) &&
          expected == (W)VkKeyScanExA((char)ch, layout));
}
void start(void) {
    layout = GetKeyboardLayout(0);
    CHECK(layout, 1);
    convert('A', 0);
    convert('A', Shift);
    convert('A', Caps);
    convert('A', Shift | Caps);
    convert('C', Ctrl);
    convert('Z', Ctrl | Shift);
    convert('2', Shift);
    convert(0xbd, Shift);
    convert(0xbf, 0);
    convert(9, 0);
    convert(13, 0);
    convert(0x71, 0);
    convert(0x25, 0);
    static const char chars[] = "aZ9@_?., {}";
    for (U i = 0; i < sizeof chars - 1; i++)
        reverse(chars[i]);
    field((W)VkKeyScanExW(0x65e5, layout));
    finish(0);
}

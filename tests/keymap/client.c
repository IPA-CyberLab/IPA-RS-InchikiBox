// No keyboard injection or global state changes. Change just this thread's
// 256-byte keyboard snapshot and restore the original before returning.
#include "../editor/windows.h"
typedef unsigned char B;
API H GetStdHandle(U);
API int PeekMessageW(Message *, H, U, U, U);
API U MapVirtualKeyW(U, U);
API U MapVirtualKeyA(U, U);
API int GetKeyboardState(B *);
API int SetKeyboardState(const B *);
API short GetKeyState(int);
static U output[96], used;
static void note(U v) {
    if (used >= 95)
        ExitProcess(99);
    output[used++] = v;
}
void start(void) {
    Message m;
    PeekMessageW(&m, 0, 0, 0, 0);
    for (U k = 'A'; k <= 'Z'; k++)
        note(MapVirtualKeyW(k, 4));
    for (U k = '0'; k <= '9'; k++)
        note(MapVirtualKeyA(k, 4));
    static const B keys[] = {0x10, 0x11, 0xa0, 0xa2, 8,  9,  13, 27, 32,
                             33,   34,   35,   36,   37, 38, 39, 40, 46};
    for (U i = 0; i < sizeof keys; i++)
        note(MapVirtualKeyW(keys[i], 4));
    for (U k = 0x70; k <= 0x7b; k++)
        note(MapVirtualKeyW(k, 4));
    note(MapVirtualKeyW(0x25, 0));
    note(MapVirtualKeyW(0x1d, 3));
    note(MapVirtualKeyW(0xe01d, 3));
    note(MapVirtualKeyW(0xe04b, 3));
    note(MapVirtualKeyA(0x2a, 1));
    note(MapVirtualKeyA(0x1e, 1));
    note(MapVirtualKeyW('A', 2));
    note(MapVirtualKeyA('1', 2));
    B prior[256], state[256];
    if (!GetKeyboardState(prior))
        ExitProcess(1);
    for (U i = 0; i < 256; i++)
        state[i] = 0;
    state[0x11] = state[0xa2] = state['C'] = 0x80;
    state[0x14] = 1;
    note(SetKeyboardState(state));
    note((W)GetKeyState(0x11));
    note((W)GetKeyState(0xa2));
    note((W)GetKeyState(0x14));
    note((W)GetKeyState('C'));
    note((W)GetKeyState('D'));
    state[0x11] = state['C'] = state[0x14] = 0;
    note(GetKeyboardState(state));
    note(state[0x11]);
    note(state['C']);
    note(state[0x14]);
    note(SetKeyboardState(prior));
    output[95] = used;
    U n;
    if (!WriteFile(GetStdHandle(-11), output, sizeof output, &n, 0) || n != sizeof output)
        ExitProcess(98);
    ExitProcess(0);
}

#include "../appdesk/api.h"
#include "engine.h"
enum { App = Calculator, X = 705, Y = 16, Width = 304, Height = 352, Blue = 0x274b78 };
static Machine machine;
static const W *status;
static const char keys[] = "CBS/789*456-123+V0K=";
static const W *const names[] = {L"AC", L"戻す", L"+/-",  L"÷", L"7",    L"8", L"9",
                                 L"×",  L"4",    L"5",    L"6", L"-",    L"1", L"2",
                                 L"3",  L"+",    L"貼付", L"0", L"複写", L"="};
static void segment(H dc, int x, int y, W c) {
    static const unsigned char mask[] = {63, 6, 91, 79, 102, 109, 125, 7, 127, 111};
    U bits = c == '-' ? 64 : mask[c - '0'];
    static const int strokes[7][4] = {{2, 0, 12, 3},  {14, 2, 3, 13}, {14, 17, 3, 13},
                                      {2, 29, 12, 3}, {0, 17, 3, 13}, {0, 2, 3, 13},
                                      {2, 14, 12, 3}};
    for (U i = 0; i < 7; i++)
        if (bits & (1u << i)) {
            const int *a = strokes[i];
            block(dc, x + a[0], y + a[1], a[2], a[3], 0xe1f3fc);
        }
}
static W *value_text(W *end) {
    int value = machine.value;
    *end = 0;
    U remaining = value < 0 ? -value : value;
    do {
        *--end = '0' + remaining % 10;
        remaining /= 10;
    } while (remaining);
    if (value < 0)
        *--end = '-';
    return end;
}
static int paste(void) {
    if (!OpenClipboard(window))
        return 0;
    H h = GetClipboardData(13);
    int valid = 0;
    if (h) {
        Word size = GlobalSize(h) / 2;
        const W *s = GlobalLock(h);
        if (s) {
            U i = 0;
            int negative = size && s[0] == '-';
            if (negative || (size && s[0] == '+'))
                ++i;
            U start = i;
            int value = 0;
            while (i < size && i - start < 9 && s[i] >= '0' && s[i] <= '9')
                value = 10 * value + s[i++] - '0';
            if (i > start && i < size && !s[i]) {
                if (machine.error)
                    push(&machine, 'C');
                enter(&machine, negative ? -value : value);
                valid = 1;
            }
            GlobalUnlock(h);
        }
    }
    CHECK(CloseClipboard(), 40);
    return valid;
}
static void paint(H dc, Rect r) {
    block(dc, 0, 0, r.right, r.bottom, 0xe5edf6);
    block(dc, 0, 0, r.right, 78, 0x172e4a);
    const W *tip = machine.error == DivideByZero ? L"０で割れません"
                   : machine.error == TooLarge   ? L"９桁を超えました"
                                                 : status;
    text(dc, 12, 9, tip, 0xbeddf9);
    text(dc, 227, 9, ARCH, 0xbeddf9);
    if (machine.error)
        text(dc, 12, 42, L"AC か数字でやり直す", 0xffb07b);
    else {
        W buffer[12];
        W *s = value_text(buffer + 11);
        if (machine.op) {
            W operation[] = {(W)machine.op, 0};
            text(dc, 15, 42, operation, 0xffbd79);
        }
        int x = 275 - length(s) * 22;
        while (*s) {
            segment(dc, x, 34, *s++);
            x += 22;
        }
    }
    for (int i = 0; i < 20; i++) {
        int x = 12 + i % 4 * 67, y = 89 + i / 4 * 44;
        int op = i % 4 == 3;
        U fill = op ? Blue : (i < 3 || i == 16 || i == 18 ? 0xc6d8ec : 0xfffefa);
        if (i == 19)
            fill = 0xf6b153;
        if (pressed == i + 1)
            fill = 0x7eb9db;
        block(dc, x, y + 2, 62, 37, 0xa3b5c9);
        block(dc, x, y, 62, 37, fill);
        int pad = i == 1 || i == 16 || i == 18 ? 15
                  : i == 3 || i == 7           ? 23
                                               : 31 - 4 * (int)length(names[i]);
        text(dc, x + pad, y + 11, names[i], op && i != 19 ? 0xffffff : 0x142f4a);
    }
    if (r.right > 600) {
        text(dc, 332, 110, L"整数は９桁まで", Blue);
        text(dc, 332, 155, L"割り算は小数部を切り捨てます", Blue);
        text(dc, 332, 200, L"Ctrl+C  で答えを複写", Blue);
        text(dc, 332, 245, L"Ctrl+V  で整数を貼り付け", Blue);
    }
}
static int hit(int x, int y) {
    for (int i = 0; i < 20; i++)
        if (contains(x, y, 12 + i % 4 * 67, 89 + i / 4 * 44, 62, 37))
            return i + 1;
    return 0;
}
static void apply(int key) {
    if (key == 'K') {
        W buf[12];
        status = !machine.error && copy_text(value_text(buf + 11)) ? L"複写しました" : L"複写失敗";
    } else if (key == 'V')
        status = paste() ? L"貼り付けました" : L"整数を選んでください";
    else {
        push(&machine, key);
        status = key == '/' || machine.op == '/' ? L"整数の割り算" : L"整数 ９桁";
    }
}
static void choose(int id) {
    apply(keys[id - 1]);
}
static int shortcut(Word key, int ctrl) {
    if (ctrl && key == 'C')
        apply('K');
    else if (ctrl && key == 'V')
        apply('V');
    else if (ctrl)
        return 0;
    else if (key == 8)
        apply('B');
    else if (key == 46)
        apply('C');
    else if (key == 13)
        apply('=');
    else if (key >= 96 && key <= 105)
        apply('0' + key - 96);
    else if (key == 106 || key == 107 || key == 109 || key == 111)
        apply(key == 106 ? '*' : key == 107 ? '+' : key == 109 ? '-' : '/');
    else
        return 0;
    return 1;
}
static int custom(U event, Word w, Word l) {
    (void)l;
    if (event != 0x102)
        return 0;
    if ((w >= '0' && w <= '9') || w == '+' || w == '-' || w == '*' || w == '/' || w == '=')
        apply(w);
    else if (w == 'C' || w == 'c')
        apply('C');
    else
        return 0;
    refresh();
    return 1;
}
static void setup(void) {
    if (!status)
        status = L"整数 ９桁";
}
static void finish(void) {
}
#include "../appdesk/loop.h"

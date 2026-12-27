// CP932 must be tested independently of the English smoke hosts. A short
// buffer must never expose half of the second double-byte character.
#include "../awbase/api.h"
API U GetACP(void);
static const char japanese[] = "\x93\xfa\x96\x7b"
                               "A";
static void copy_out(U capacity, U via) {
    char b[12];
    for (U i = 0; i < sizeof b; i++)
        b[i] = '#';
    U copied = via == 0   ? GetWindowTextA(target, b, capacity)
               : via == 1 ? GetDlgItemTextA(root, FieldID, b, capacity)
               : via == 2 ? SendMessageA(target, Reading, capacity, (Word)b)
                          : SendDlgItemMessageA(root, FieldID, Reading, capacity, (Word)b);
    note(copied);
    for (U i = 0; i < 7; i++)
        note((unsigned char)b[i]);
}
void start(void) {
    CHECK(GetACP() == 932, 72);
    setup_text(Edit);
    CHECK(SetDlgItemTextA(root, FieldID, japanese), 73);
    W value[10];
    U len = GetWindowTextW(target, value, 10);
    CHECK(len == 3 && equal(value, L"日本A"), 74);
    note(len);
    note(value[0]);
    note(value[1]);
    note(value[2]);
    note(GetWindowTextLengthA(target));
    note(SendMessageA(target, Length, 0, 0));
    for (U n = 1; n <= 7; n++)
        copy_out(n, n % 4);
    CHECK(SetWindowTextW(target, L""), 75);
    CHECK(SendMessageA(target, Writing, 0, (Word)japanese), 76);
    CHECK(GetDlgItemTextW(root, FieldID, value, 10) == 3 && equal(value, L"日本A"), 77);
    copy_out(8, 2);
    finish_tree(root);
}

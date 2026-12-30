#include "../clipmeta/api.h"
static void call(D which) {
    SetLastError(Marker);
    D answer;
    switch (which) {
    case 0:
        answer = OpenClipboard(window);
        break;
    case 1:
        answer = OpenClipboard(0);
        break;
    case 2:
        answer = CloseClipboard();
        break;
    case 3:
        answer = EnumClipboardFormats(0);
        break;
    case 4:
        answer = EnumClipboardFormats(0x3fff);
        break;
    case 5:
        answer = EnumClipboardFormats(UnicodeText);
        break;
    case 6:
        answer = EmptyClipboard();
        break;
    default:
        answer = IsClipboardFormatAvailable(UnicodeText);
    }
    note(answer);
    note(GetLastError());
    H who = GetOpenClipboardWindow();
    note(who ? who == window ? 1 : 2 : 0);
    note(GetClipboardOwner() == window);
}
void start(void) {
    begin();
    put(UnicodeText, L"Z", 4);
    call(0);
    call(1);
    call(3);
    call(4);
    call(5);
    call(2);
    call(2);
    CHECK(GetClipboardOwner() == window, 20);
    call(3);
    call(6);
    call(7);
    call(1);
    call(1);
    call(0);
    call(5);
    call(2);
    call(2);
    CHECK(OpenClipboard(window) && GetClipboardOwner() == window, 20);
    done();
}

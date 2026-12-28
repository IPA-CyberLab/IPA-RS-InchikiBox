// A five- or thirteen-line Unicode pad. The editable text is always owned by the
// Windows EDIT controls. Save a UTF-16LE BOM and CRLF after each line.
#include "../appdesk/api.h"
enum {
    App = Paper,
    X = 254,
    Y = 16,
    Width = 436,
    Height = 352,
    ShortRows = 5,
    MaxRows = 13,
    Limit = 22,
    First = 101,
    Save = 1,
    Read,
    Blue = 0x155650
};
static W lines[MaxRows][Limit + 1], file_data[1 + MaxRows * (Limit + 2)];
static const W path[] = L"机のメモ.txt", temporary[] = L"机のメモ.new";
static H edit[MaxRows];
static int loaded, dirty, filling;
static U row, count;
static int footer(void) {
    return 270 + ((int)count - ShortRows) * 42;
}
static const W *status;
static int read_note(void) {
    H file = CreateFileW(path, 0x80000000, 1, 0, 3, 0x80, 0);
    if (file == (H) ~(Word)0)
        return GetLastError() == 2 && !loaded;
    Word size;
    U used;
    int ok = GetFileSizeEx(file, &size) && size <= sizeof file_data && size >= 2 && !(size & 1) &&
             ReadFile(file, file_data, (U)size, &used, 0) && used == size;
    if (!CloseHandle(file) || !ok || file_data[0] != 0xfeff)
        return 0;
    // Validate the entire document before replacing any on-screen line.
    W staged[MaxRows][Limit + 1];
    U at = 1;
    for (U i = 0; i < count; i++) {
        U j = 0;
        while (at < used / 2 && file_data[at] != 13) {
            W c = file_data[at++];
            if (j == Limit || c < 32 || (c >= 0xd800 && c <= 0xdfff) || c >= 0xfffe)
                return 0;
            staged[i][j++] = c;
        }
        if (at + 2 > used / 2 || file_data[at + 1] != 10)
            return 0;
        at += 2;
        while (j <= Limit)
            staged[i][j++] = 0;
    }
    if (at != used / 2)
        return 0;
    for (U i = 0; i < count; i++)
        for (U j = 0; j <= Limit; j++)
            lines[i][j] = staged[i][j];
    status = L"読込済み";
    return 1;
}
static int save_note(void) {
    U n = 0;
    file_data[n++] = 0xfeff;
    for (U i = 0; i < count; i++) {
        for (U j = 0; j < Limit && lines[i][j]; j++) {
            W c = lines[i][j];
            if (c < 32 || (c >= 0xd800 && c <= 0xdfff) || c >= 0xfffe)
                return 0;
            file_data[n++] = c;
        }
        file_data[n++] = 13;
        file_data[n++] = 10;
    }
    H file = CreateFileW(temporary, 0x40000000, 0, 0, 2, 0x80, 0);
    if (file == (H) ~(Word)0)
        return 0;
    U written;
    int ok = WriteFile(file, file_data, n * 2, &written, 0) && written == n * 2 &&
             FlushFileBuffers(file);
    return CloseHandle(file) && ok && MoveFileExW(temporary, path, 1);
}
static void paint(H dc, Rect r) {
    block(dc, 0, 0, r.right, r.bottom, 0xfffdf6);
    block(dc, 0, 0, r.right, 44, Blue);
    block(dc, 0, 0, 6, 44, 0xf7bc5e);
    text(dc, 18, 14, path, 0xfffdf6);
    text(dc, 162, 14, status, 0xc5efde);
    text(dc, r.right - 59, 14, ARCH, 0xc5efde);
    for (U i = 0; i < count; i++) {
        W number[] = {'1', '0' + (i + 1) % 10, 0};
        int single = i < 9;
        text(dc, single ? 13 : 5, 63 + 42 * i, number + single, Blue);
    }
    int y = footer();
    block(dc, 0, y - 6, r.right, 56, 0xd1f0e0);
    text(dc, 15, y + 12, L"Enter で次の行", Blue);
    block(dc, 165, y, 98, 36, pressed == Read ? 0x75cfaf : 0xfffdf6);
    text(dc, 174, y + 10, L"再読込 F5", Blue);
    block(dc, 272, y, 133, 36, pressed == Save ? 0x2d907c : Blue);
    text(dc, 287, y + 10, L"保存  Ctrl+S", 0xfffdf6);
    if (r.right >= 820) {
        text(dc, 458, 67, L"セッション内で使えるキー", Blue);
        text(dc, 458, 109, L"Ctrl+A   行を選択", Blue);
        text(dc, 458, 151, L"Ctrl+V   日付や答えを貼り付け", Blue);
        text(dc, 458, 193, L"Ctrl+W   この窓を閉じる", Blue);
        text(dc, 458, 235, tall ? L"１行２２文字まで、１３行" : L"１行２２文字まで、５行", Blue);
    }
}
static int hit(int x, int y) {
    if (contains(x, y, 165, footer(), 98, 36))
        return Read;
    if (contains(x, y, 272, footer(), 133, 36))
        return Save;
    return 0;
}
static void choose(int id) {
    if (id == Save) {
        int ok = save_note();
        if (ok)
            dirty = 0;
        status = ok ? L"保存しました" : L"保存失敗";
    } else if (dirty)
        status = L"先に保存してください";
    else if (!read_note())
        status = L"読込失敗";
    else {
        filling = 1;
        for (U i = 0; i < count; i++)
            CHECK(SetWindowTextW(edit[i], lines[i]), 30);
        filling = 0;
    }
    SetFocus(edit[row]);
}
static int shortcut(Word key, int ctrl) {
    if (ctrl && key == 'S')
        choose(Save);
    else if (key == 0x74)
        choose(Read);
    else if (key == 9 || key == 13 || key == 38 || key == 40) {
        U step = key == 38 || (key == 9 && GetKeyState(16) < 0) ? count - 1 : 1;
        SetFocus(edit[(row + step) % count]);
    } else
        return 0;
    return 1;
}
static int custom(U event, Word w, Word l) {
    if (event == 6) {
        DefWindowProcW(window, event, w, l);
        if ((W)w && !(w >> 16))
            SetFocus(edit[row]);
        return 1;
    }
    if (event != 0x111)
        return 0;
    U i = (W)w - First;
    if (!filling && i < count && (H)l == edit[i]) {
        if ((W)(w >> 16) == 0x100)
            row = i;
        if ((W)(w >> 16) == 0x300) {
            U len = GetWindowTextW(edit[i], lines[i], Limit + 1);
            CHECK(len <= Limit, 31);
            lines[i][len] = 0;
            dirty = 1;
            status = L"未保存";
            refresh();
        }
    }
    return 1;
}
static void setup(void) {
    if (!loaded) {
        count = tall ? MaxRows : ShortRows;
        status = L"新しい文書";
        CHECK(read_note(), 32);
        loaded = 1;
    }
    for (U i = 0; i < count; i++) {
        edit[i] = CreateWindowExW(0, L"EDIT", lines[i], 0x50010080, 32, 55 + 42 * i, 372, 31,
                                  window, (H)(Word)(First + i), instance, 0);
        CHECK(edit[i], 33);
        SendMessageW(edit[i], 0xc5, Limit, 0);
        SendMessageW(edit[i], 0xd3, 3, 0x80008);
    }
}
static void finish(void) {
}
#include "../appdesk/loop.h"

// Month-specific writing desk. Four guest processes share a desktop and
// a shutdown event. All persistent data stays in the caller's Win32 volume.
#include "../form/api.h"
API const W *GetCommandLineW(void);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API int InvalidateRect(H, const Rect *, int);
API U MsgWaitForMultipleObjectsEx(U, const H *, U, U, U);
API int PeekMessageW(Message *, H, U, U, U);
API int FlushFileBuffers(H);
API int MoveFileExW(const W *, const W *, U);
API int GetFileSizeEx(H, Word *);

enum {
    Dates = 31,
    Lines = 4,
    Capacity = 15,
    Signature = 0x31444249,
    DayList = 40,
    Prev,
    Next,
    Keep,
    FirstField = 50,
    AddDay = 0x180,
    SelectDay = 0x186,
    CurrentDay = 0x188,
    RowHeight = 0x1a0
};
typedef struct {
    U format, month, day, reserved;
    W line[Dates][Lines][Capacity + 1];
} Diary;
_Static_assert(sizeof(Diary) == 3984, "monthly file with fixed width UTF-16 lines");
static Diary book;
static H closing, page, list, edits[Lines], instance;
static U second, live, filling, row;
static const W *notice;
static const W *const titles[] = {L"日別メモ・１２月", L"日別メモ・１月"};
static const W *const months[] = {L"２０２６年１２月", L"２０２７年１月"};
static const W *const files[] = {L"１２月の手帳.dat", L"１月の手帳.dat"};
static const W *const staging[] = {L"１２月の手帳.tmp", L"１月の手帳.tmp"};
static const U monthID[] = {202612, 202701};
static const W weekdays[] = L"日月火水木金土";
static U weekday(U index) {
    return (index + (second ? 5 : 2)) % 7;
}
static U length(const W *s) {
    U n = 0;
    while (s[n])
        n++;
    return n;
}
static void refresh(void) {
    if (live)
        CHECK(InvalidateRect(page, 0, 0) && UpdateWindow(page), 21);
}
static void validate(void) {
    CHECK(book.format == Signature && book.month == monthID[second] && book.day < Dates &&
              !book.reserved,
          22);
    for (U d = 0; d < Dates; d++)
        for (U i = 0; i < Lines; i++) {
            int ended = 0;
            for (U j = 0; j <= Capacity; j++) {
                W c = book.line[d][i][j];
                if (!c)
                    ended = 1;
                else
                    CHECK(!ended && c >= 32 && (c < 0xd800 || c > 0xdfff) && c < 0xfffe, 23);
            }
            CHECK(ended, 24);
        }
}
static void read_book(void) {
    H f = CreateFileW(files[second], 0x80000000, 1, 0, 3, 0x80, 0);
    if (f == (H) ~(Word)0) {
        CHECK(GetLastError() == 2, 25);
        book.format = Signature;
        book.month = monthID[second];
        notice = L"新しい手帳";
        return;
    }
    Word size;
    U count;
    CHECK(GetFileSizeEx(f, &size) && size == sizeof book &&
              ReadFile(f, &book, sizeof book, &count, 0) && count == sizeof book && CloseHandle(f),
          26);
    validate();
    notice = L"読込済み";
}
static void save_book(void) {
    validate();
    H f = CreateFileW(staging[second], 0x40000000, 0, 0, 2, 0x80, 0);
    int ok = f != (H) ~(Word)0;
    if (ok) {
        U written;
        ok = WriteFile(f, &book, sizeof book, &written, 0) && written == sizeof book &&
             FlushFileBuffers(f);
        if (!CloseHandle(f))
            ok = 0;
    }
    notice = ok && MoveFileExW(staging[second], files[second], 1) ? L"保存済み" : L"保存失敗";
    refresh();
}
static void note_change(U i) {
    W *text = book.line[book.day][i];
    U n = GetWindowTextW(edits[i], text, Capacity + 1);
    CHECK(n <= Capacity, 27);
    for (U j = n; j <= Capacity; j++)
        text[j] = 0;
    notice = L"未保存";
    refresh();
}
static void show_day(U day) {
    CHECK(day < Dates && SendMessageW(list, SelectDay, day, 0) == day, 28);
    filling = 1;
    book.day = day;
    for (U i = 0; i < Lines; i++)
        CHECK(SetWindowTextW(edits[i], book.line[day][i]), 29);
    filling = 0;
    row = 0;
    if (live)
        SetFocus(edits[0]);
    refresh();
}
#include "paint.h"
static void command(U id) {
    if (id == Prev)
        show_day((book.day + Dates - 1) % Dates);
    if (id == Next)
        show_day((book.day + 1) % Dates);
    if (id == Keep) {
        save_book();
        SetFocus(edits[row]);
    }
}
static Word window(H h, U message, Word w, Word l) {
    if (message == 0x24) {
        int *info = (int *)l;
        info[6] = 472;
        info[7] = 346;
        return 0;
    }
    if (message == 16) {
        CHECK(SetEvent(closing), 34);
        live = 0;
        CHECK(DestroyWindow(h), 35);
        return 0;
    }
    if (message == 2) {
        PostQuitMessage(0);
        return 0;
    }
    if (live && message == 15) {
        paint_page(h);
        return 0;
    }
    if (live && message == 5 && w != 1) {
        refresh();
        return 0;
    }
    if (live && message == 6) {
        Word result = DefWindowProcW(h, message, w, l);
        if ((W)w && !(w >> 16))
            SetFocus(edits[row]);
        return result;
    }
    if (live && message == 0x111) {
        U id = (W)w, code = (W)(w >> 16);
        if (!filling && id >= FirstField && id < FirstField + Lines &&
            edits[id - FirstField] == (H)l) {
            if (code == 0x300)
                note_change(id - FirstField);
            if (code == 0x100)
                row = id - FirstField;
        }
        if (id == DayList && (H)l == list && code == 1) {
            Word selected = SendMessageW(list, CurrentDay, 0, 0);
            if (selected < Dates)
                show_day((U)selected);
        }
        if (id >= Prev && id <= Keep && !code)
            command(id);
        return 0;
    }
    return DefWindowProcW(h, message, w, l);
}
static H control(const W *kind, const W *title, U flags, U id, int x, int y, int width,
                 int height) {
    H child = CreateWindowExW(0, kind, title, 0x50010000 | flags, x, y, width, height, page,
                              (H)(Word)id, instance, 0);
    CHECK(child, 36);
    return child;
}
static void setup(void) {
    static Class c;
    c.instance = instance = GetModuleHandleW(0);
    c.name = titles[second];
    c.proc = window;
    CHECK(RegisterClassW(&c), 37);
    page = CreateWindowExW(0, c.name, c.name, 0x00cf0000, 24 + 504 * second, 19, 472, 346, 0, 0,
                           instance, 0);
    CHECK(page, 38);
    list = control(L"LISTBOX", L"", 0x101, DayList, 16, 59, 109, 216);
    CHECK(!SendMessageW(list, RowHeight, 0, 24), 39);
    for (U day = 0; day < Dates; day++) {
        W name[] = {'0' + (day + 1) / 10,
                    '0' + (day + 1) % 10,
                    L'日',
                    L' ',
                    L'（',
                    weekdays[weekday(day)],
                    L'）',
                    0};
        CHECK(SendMessageW(list, AddDay, 0, (Word)name) == day, 40);
    }
    for (U i = 0; i < Lines; i++) {
        edits[i] = control(L"EDIT", L"", 0x80, FirstField + i, 164, 59 + 43 * i, 276, 31);
        SendMessageW(edits[i], LimitText, Capacity, 0);
        SendMessageW(edits[i], SetMargins, 3, 0x80008);
    }
    control(L"BUTTON", L"前日 F6", 0, Prev, 142, 235, 87, 31);
    control(L"BUTTON", L"翌日 F7", 0, Next, 239, 235, 87, 31);
    control(L"BUTTON", L"月を保存", 0, Keep, 336, 235, 104, 31);
    show_day(book.day);
    live = 1;
    // Both notebooks start minimized. The existing calendar's active
    // window keeps keyboard focus until the operator selects a notebook.
    ShowWindow(page, 7);
}
static int shortcut(Word key) {
    if (key == 27)
        SendMessageW(page, 16, 0, 0);
    else if (key == 9 || key == 13 || key == 38 || key == 40) {
        U step = (key == 38 || (key == 9 && GetKeyState(16) < 0)) ? Lines - 1 : 1;
        SetFocus(edits[(row + step) % Lines]);
    } else if (key == 0x75 || key == 0x76)
        command(key == 0x75 ? Prev : Next);
    else if (key == 'S' && GetKeyState(17) < 0)
        command(Keep);
    else
        return 0;
    return 1;
}
void start(void) {
    const W *args = GetCommandLineW();
    U n = length(args);
    CHECK(n > 2 && args[n - 2] == ' ', 41);
    second = args[n - 1] - '1';
    CHECK(second <= 1, 42);
    closing = CreateEventW(0, 1, 0, L"冬の予定表を閉じる");
    CHECK(closing, 43);
    read_book();
    setup();
    while (live) {
        U reason = MsgWaitForMultipleObjectsEx(1, &closing, 0xffffffffu, 0x4ff, 4);
        if (!reason) {
            SendMessageW(page, 16, 0, 0);
            break;
        }
        CHECK(reason == 1, 44);
        Message m;
        while (live && PeekMessageW(&m, 0, 0, 0, 1)) {
            if (m.msg == 18) {
                live = 0;
                break;
            }
            if (m.msg != 256 || !shortcut(m.wp)) {
                TranslateMessage(&m);
                DispatchMessageW(&m);
            }
        }
    }
    CHECK(CloseHandle(closing), 45);
    ExitProcess(0);
}

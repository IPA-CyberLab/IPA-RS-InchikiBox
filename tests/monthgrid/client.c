#include "../appdesk/api.h"
#include "dates.h"
enum {
    App = Month,
    X = 392,
    Y = 16,
    Width = 416,
    Height = 352,
    Prev = 40,
    Today,
    Next,
    Copy,
    Plum = 0x723550
};
static Date current, selected;
static const W *status;
static const W *const week[] = {L"日", L"月", L"火", L"水", L"木", L"金", L"土"};
static void get_today(void) {
    Civil now;
    GetLocalTime(&now);
    CHECK(now.year >= 1900 && now.year < 2100 && now.month && now.month <= 12 && now.day &&
              now.day <= days_in(now.year, now.month),
          50);
    current = (Date){now.year, now.month, now.day};
    selected = current;
}
static W *stamp(void) {
    static W s[] = L"0000/00/00";
    digits(s, selected.year, 4);
    digits(s + 5, selected.month, 2);
    digits(s + 8, selected.day, 2);
    return s;
}
static void button(H dc, int x, int y, int w, int id, int pad, const W *s) {
    block(dc, x, y, w, 30, pressed == id ? 0xf8b875 : 0xfffcf5);
    text(dc, x + pad, y + 7, s, Plum);
}
static void paint(H dc, Rect r) {
    block(dc, 0, 0, r.right, r.bottom, 0xfffcf5);
    block(dc, 0, 0, r.right, 48, Plum);
    W year[] = L"0000年 00月";
    digits(year, selected.year, 4);
    digits(year + 6, selected.month, 2);
    text(dc, 16, 16, year, 0xfffcf5);
    button(dc, 144, 9, 72, Prev, 13, L"前月 <");
    button(dc, 225, 9, 72, Today, 20, L"今日");
    button(dc, 306, 9, 78, Next, 15, L"翌月 >");
    block(dc, 0, 48, r.right, 31, 0xf4d5da);
    for (int i = 0; i < 7; i++)
        text(dc, 33 + i * 54, 56, week[i], i == 0 ? 0x992734 : i == 6 ? 0x225990 : Plum);
    int offset = first_column(selected);
    int days = days_in(selected.year, selected.month);
    for (int i = 1; i <= days; i++) {
        int j = offset + i - 1, x = 14 + j % 7 * 54, y = 81 + j / 7 * 31;
        int is_selected = (U)i == selected.day;
        int today =
            selected.year == current.year && selected.month == current.month && (U)i == current.day;
        U fill = pressed == i ? 0xb96670 : is_selected ? Plum : today ? 0xf9d9a3 : 0xf4f0ec;
        U ink = (is_selected || pressed == i) ? 0xffffff
                : j % 7 == 0                  ? 0x9a303e
                : j % 7 == 6                  ? 0x235a8e
                                              : 0x302337;
        block(dc, x, y, 50, 28, fill);
        W d[] = L"00";
        digits(d, i, 2);
        text(dc, x + 17, y + 6, d, ink);
        if (today)
            block(dc, x + 6, y + 12, 5, 5, ink);
    }
    block(dc, 0, 271, r.right, 45, 0xf4d5da);
    text(dc, 14, 285, stamp(), Plum);
    text(dc, 111, 285, status, Plum);
    button(dc, 261, 277, 123, Copy, 13, L"複写 Ctrl+C");
    if (r.right >= 700) {
        text(dc, 442, 90, ARCH, Plum);
        text(dc, 442, 132, L"矢印   前後の日付を選択", Plum);
        text(dc, 442, 174, L"F6 / F7   前月・翌月", Plum);
        text(dc, 442, 216, L"Home   今日に戻る", Plum);
    }
}
static int hit(int x, int y) {
    if (contains(x, y, 144, 9, 72, 30))
        return Prev;
    if (contains(x, y, 225, 9, 72, 30))
        return Today;
    if (contains(x, y, 306, 9, 78, 30))
        return Next;
    if (contains(x, y, 261, 277, 123, 30))
        return Copy;
    int offset = first_column(selected);
    int days = days_in(selected.year, selected.month);
    for (int i = 1; i <= days; i++) {
        int j = offset + i - 1;
        if (contains(x, y, 14 + j % 7 * 54, 81 + j / 7 * 31, 50, 28))
            return i;
    }
    return 0;
}
static void choose(int id) {
    status = L"選択中";
    if (id == Today)
        get_today();
    else if (id == Copy)
        status = copy_text(stamp()) ? L"複写しました" : L"複写失敗";
    else if (id == Prev || id == Next) {
        if (!move_month(&selected, id == Prev ? -1 : 1))
            status = L"範囲外";
    } else
        selected.day = id;
}
static int shortcut(Word key, int ctrl) {
    if (ctrl && key == 'C')
        choose(Copy);
    else if (key == 36)
        choose(Today);
    else if (key == 33 || key == 0x75)
        choose(Prev);
    else if (key == 34 || key == 0x76)
        choose(Next);
    else if (key >= 37 && key <= 40)
        status = move_day(&selected, key == 37   ? -1
                                     : key == 38 ? -7
                                     : key == 39 ? 1
                                                 : 7)
                     ? L"選択中"
                     : L"範囲外";
    else
        return 0;
    return 1;
}
static int custom(U event, Word w, Word l) {
    (void)event;
    (void)w;
    (void)l;
    return 0;
}
static void setup(void) {
    get_today();
    status = L"今日";
}
static void finish(void) {
}
#include "../appdesk/loop.h"

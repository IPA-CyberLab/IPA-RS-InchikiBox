// All colors below are RGB. Convert only at the GDI boundary.
enum {
#if defined(PANELS) && defined(_M_ARM64)
    Navy = 0x473658,
#else
    Navy = 0x173347,
#endif
    Muted = 0x516879,
    Paper = 0xfffefa,
#if defined(PANELS) && defined(_M_ARM64)
    Sea = 0x805079,
#else
    Sea = 0x006e6a,
#endif
    Mint = 0xc7eee4,
    Sand = 0xffca83,
    Ink = 0x192e3c,
    LineColor = 0xe4e9e7,
    White = 0xffffff
};
enum { New = 1, Save, Exit, Rescan, Prev, Next, Undo, Copy, Paste, Reload, Edit, Item = 32 };
static U pressed, active;
static U bgr(U rgb) {
    return ((rgb & 255) << 16) | (rgb & 0xff00) | (rgb >> 16);
}
static void fill(H dc, int x, int y, int w, int h, U color) {
    Rect area = {x, y, x + w, y + h};
    H brush = CreateSolidBrush(bgr(color));
    CHECK(brush && FillRect(dc, &area, brush) && DeleteObject(brush), 15);
}
static void run(H dc, int x, int y, const W *text, U n, U color) {
    if (!n)
        return;
    CHECK(SetTextColor(dc, bgr(color)) != ~0u && TextOutW(dc, x, y, text, (int)n), 16);
}
static void label(H dc, int x, int y, const W *text, U color) {
    U n = 0;
    while (text[n])
        n++;
    run(dc, x, y, text, n, color);
}
static void number(H dc, int x, int y, U n, U color) {
    W digits[8];
    U used = 0;
    do {
        digits[7 - used++] = '0' + n % 10;
        n /= 10;
    } while (n);
    run(dc, x - 8 * used, y, digits + 8 - used, used, color);
}
typedef struct {
    U id;
    int x, y, width;
    const W *text;
} Button;
static const Button buttons[] = {{New, 272, 10, 68, L"新規"},
                                 {Save, 348, 10, 82, L"保存  F2"},
                                 {Exit, 440, 10, 60, L"終了"},
                                 {Rescan, 86, 55, 50, L"更新"},
                                 {Prev, 12, ToolbarY, 56, L"前へ"},
                                 {Next, 77, ToolbarY, 56, L"次へ"},
                                 {Undo, 167, ToolbarY, 102, L"元に戻す"},
                                 {Copy, 277, ToolbarY, 88, L"コピー"},
                                 {Paste, 373, ToolbarY, 119, L"貼り付け"}};
#define COUNT(array) (sizeof(array) / sizeof((array)[0]))
#ifdef CHOICES
#include "../choices/menu.h"
#endif
static int enabled(U id) {
    return (id != Prev || page) && (id != Next || page + Page < files) && (id != Undo || can_undo);
}
static U hit(int x, int y) {
#ifdef CHOICES
    if (menu.count)
        return menu_hit(x, y);
#endif
    for (U i = 0; i < COUNT(buttons); i++) {
        const Button *b = buttons + i;
        if (x >= b->x && x < b->x + b->width && y >= b->y && y < b->y + 28 && enabled(b->id))
            return b->id;
    }
    if (x >= 8 && x < 138 && y >= 91 && y < 91 + 30 * Page) {
        U row = page + (U)(y - 91) / 30;
        if (row < files)
            return Item + entries[row];
    }
    if (x >= 154 && x < 502 && y >= Top - 3 && y < Top + Pitch * Rows)
        return Edit;
    if (opened && x >= 155 && x < 264 && y >= 50 && y < 86)
        return Reload;
    return 0;
}
static void controls(H dc, int left, int top) {
    for (U i = 0; i < COUNT(buttons); i++) {
        const Button *b = buttons + i;
        if (b->x + b->width <= left || b->y + 28 <= top)
            continue;
        int ok = enabled(b->id);
        U face = b->id == Save ? Sand : b->y < 40 ? 0x315669 : b->id == Paste ? Sea : 0xdfeae9;
        U color = b->id == Save ? Navy : b->y < 40 || b->id == Paste ? White : Sea;
        if (!ok) {
            face = 0xe7edee;
            color = 0x788b92;
        }
        if (active == b->id) {
            face = Ink;
            color = White;
        }
        fill(dc, b->x, b->y, b->width, 28, face);
        U n = 0;
        while (b->text[n])
            n++;
        Size size;
        CHECK(GetTextExtentPoint32W(dc, b->text, (int)n, &size), 17);
        run(dc, b->x + (b->width - size.x) / 2, b->y + 6, b->text, n, color);
    }
}
static void sidebar(H dc) {
    fill(dc, 0, 48, 146, WindowHeight - 48, 0xf0f5f5);
    fill(dc, 145, 48, 1, WindowHeight - 48, 0xcddada);
    label(dc, 13, 61, L"文書", Muted);
    number(dc, 73, 61, files, Muted);
    for (U row = 0; row < Page && page + row < files; row++) {
        int y = 91 + 30 * row;
        U id = entries[page + row];
        int selected = opened == id;
        if (selected || active == Item + id) {
            fill(dc, 7, y, 131, 28, active == Item + id ? 0xb3dcd9 : Mint);
            fill(dc, 7, y, 3, 28, Sea);
        }
        fill(dc, 18, y + 7, 11, 14, selected ? Sea : 0x8097a3);
        fill(dc, 20, y + 11, 7, 1, White);
        fill(dc, 20, y + 14, 5, 1, White);
        label(dc, 38, y + 6, name(id), selected ? Sea : Navy);
    }
    if (!files) {
        label(dc, 13, 106, L"文書はまだ", Muted);
        label(dc, 13, 128, L"ありません", Muted);
    }
}
static void editor(H dc) {
    layout(dc);
    fill(dc, 146, 48, 366, WindowHeight - 48, Paper);
    fill(dc, 166, 83, 326, 1, 0xcddada);
    fill(dc, 167, 63, 7, 7, modified ? 0xd27034 : Sea);
    label(dc, 184, 58, opened ? name(opened) : L"新しい文書", Navy);
#ifdef CHOICES
    if (menu.count) {
        menu_draw(dc);
        return;
    }
#endif
    if (composing)
        run(dc, 288, 58, composition + (composing > 12 ? composing - 12 : 0),
            minimum(composing, 12), Sea);
    else if (status)
        label(dc, 286, 58, status, Sea);
    else {
        number(dc, 450, 58, book.count, Muted);
        label(dc, 458, 58, L"文字", Muted);
    }
    for (U i = 0; i < Rows; i++) {
        U row = scroll + i;
        int y = Top + i * Pitch;
        fill(dc, Margin, y + 18, 326, 1, LineColor);
        if (row >= lines_used)
            continue;
        U start = lines[row].start, end = lines[row].end;
        U a = maximum(start, first()), b = minimum(end, last());
        if (a < b)
            fill(dc, Margin + x_at(row, a), y - 1, x_at(row, b) - x_at(row, a), 18, Mint);
        run(dc, Margin, y, book.text + start, end - start, Ink);
        if (row == current && first() == last())
            fill(dc, Margin + x_at(row, book.point), y - 1, 2, 18, Sea);
    }
    if (!book.count && !composing)
        label(dc, Margin + 9, Top, L"ここに入力してください", 0x748790);
    if (lines_used > Rows) {
        fill(dc, 500, Top, 3, Rows * Pitch, LineColor);
        fill(dc, 500, Top + Rows * Pitch * scroll / lines_used, 3,
             maximum(3, Rows * Pitch * Rows / lines_used), Sea);
    }
}
static void paint(H w) {
    Paint p;
    H dc = BeginPaint(w, &p);
    CHECK(dc && SetBkMode(dc, 1), 10);
    Rect bounds;
    int kind = GetClipBox(dc, &bounds);
    CHECK(kind >= 1 && kind <= 3, 11);
    if (kind != 1) {
        if (kind == 2 && bounds.right == 512 && bounds.bottom == WindowHeight)
            CHECK(PtVisible(dc, 511, WindowHeight - 1) && !PtVisible(dc, 512, WindowHeight - 1),
                  12);
        if (bounds.y < 48) {
            fill(dc, 0, 0, 512, 48, Navy);
            fill(dc, 511, 0, 1, 48, 0x456273);
            fill(dc, 15, 12, 10, 22, Sand);
            fill(dc, 27, 12, 10, 22, Mint);
            fill(dc, 18, 16, 5, 2, Navy);
            fill(dc, 30, 16, 5, 2, Navy);
            label(dc, 48, 16, L"文机", White);
            label(dc, 91, 16, L"/  " MACHINE, Mint);
#ifdef PANELS
            for (int i = 0; i < 5; i++) {
                fill(dc, 201 + i * 7, 19, 3, 3, 0xb9cdd1);
                fill(dc, 201 + i * 7, 26, 3, 3, 0xb9cdd1);
            }
#endif
        }
        if (bounds.x < 146 && bounds.bottom > 48)
            sidebar(dc);
        if (bounds.right > 146 && bounds.bottom > 48)
            editor(dc);
        controls(dc, bounds.x, bounds.y);
    }
    CHECK(EndPaint(w, &p), 13);
}

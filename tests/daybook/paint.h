static U bgr(U rgb) {
    return (rgb >> 16) | (rgb & 0xff00) | ((rgb & 255) << 16);
}
static void box(H dc, Rect r, U color) {
    H brush = CreateSolidBrush(bgr(color));
    CHECK(brush && FillRect(dc, &r, brush) && DeleteObject(brush), 30);
}
static void label(H dc, int x, int y, const W *s, U color) {
    CHECK(SetTextColor(dc, bgr(color)) != ~0u && TextOutW(dc, x, y, s, length(s)), 31);
}
static void number(H dc, int x, int y, U n, U color) {
    W digits[] = {'0' + n / 10, '0' + n % 10, 0};
    label(dc, x, y, digits, color);
}
static int first_line(U day) {
    for (U i = 0; i < Lines; i++)
        if (book.line[day][i][0])
            return (int)i;
    return -1;
}
static void paint_page(H h) {
    Paint p;
    H dc = BeginPaint(h, &p);
    Rect r;
    CHECK(dc && SetBkMode(dc, 1) && GetClientRect(h, &r), 32);
    U ink = second ? 0x683759 : 0x165552;
    U light = second ? 0xf1dfeb : 0xd4eee3;
    const U paper = 0xfffcf4;
    box(dc, r, paper);
    box(dc, (Rect){0, 0, r.right, 46}, ink);
    box(dc, (Rect){0, 0, 7, 46}, 0xefa949);
    label(dc, 18, 15, months[second], paper);
    number(dc, 171, 15, book.day + 1, paper);
    W suffix[] = {L'日', L'（', weekdays[weekday(book.day)], L'）', 0};
    label(dc, 189, 15, suffix, paper);
    label(dc, 337, 15, ARCH, light);
    U count = 0;
    for (U i = 0; i < Dates; i++)
        count += first_line(i) >= 0;
    for (U i = 0; i < Lines; i++)
        number(dc, 138, 67 + 43 * i, i + 1, ink);
    box(dc, (Rect){0, 278, r.right, r.bottom}, light);
    label(dc, 17, 284, notice, ink);
    label(dc, 142, 284, L"記入", ink);
    number(dc, 181, 284, count, ink);
    label(dc, 201, 284, L"日", ink);
    label(dc, 279, 284, L"Ctrl+S で月ごと保存", ink);
    if (r.right >= 840) {
        // Show the first nonempty line of an appointment on a larger view.
        box(dc, (Rect){457, 46, r.right, 278}, light);
        label(dc, 483, 61, L"記入した日の先頭行", ink);
        U lines = 0;
        for (U d = 0; d < Dates && lines < 8; d++) {
            int at = first_line(d);
            if (at < 0)
                continue;
            int y = 89 + 22 * lines++;
            number(dc, 483, y, d + 1, ink);
            label(dc, 514, y, book.line[d][at], ink);
        }
        if (count > lines)
            label(dc, 682, 61, L"最初の８日を表示", ink);
    }
    CHECK(EndPaint(h, &p), 33);
}

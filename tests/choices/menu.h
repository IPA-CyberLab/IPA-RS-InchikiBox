// A guest-drawn inline candidate list. All strings and ranges come through
// the public IMM interface, never from the runtime's dictionary.
API U ImmGetCandidateListW(H, U, void *, U);
API int ImmNotifyIME(H, U, U, U);
enum { ChoiceFirst = 16, ChoiceTop = 151, ChoiceHeight = 29, ChoiceWidth = 326 };
static struct {
    U count, selected, begin, end, clause, total;
    W words[3][64], reading[64];
    U sizes[3], length;
} menu;
typedef struct {
    U bytes, style, count, selected, first, page, offsets[3];
    W data[3 * 65];
} List;
static void menu_read(H context, U n) {
    List list;
    U size = ImmGetCandidateListW(context, 0, &list, sizeof list);
    if (size < 28 || size > sizeof list || size != list.bytes || list.style != 1 || !list.count ||
        list.count > 3 || list.selected >= list.count || size < 24 + 4 * list.count || size % 2 ||
        n > 64)
        return;
    for (U i = 0; i < list.count; i++) {
        U start = list.offsets[i];
        if ((start & 1) || start < 24 + 4 * list.count || start >= size)
            return;
        const W *word = (const W *)((const unsigned char *)&list + start);
        U length = 0;
        while (length < (size - start) / 2 && word[length])
            length++;
        if (!length || length > 64 || length == (size - start) / 2)
            return;
        menu.sizes[i] = length;
        for (U j = 0; j < length; j++)
            menu.words[i][j] = word[j];
    }
    U bounds[65], source[65];
    unsigned char attrs[64];
    W reading[64];
    int bytes = ImmGetCompositionStringW(context, 32, bounds, sizeof bounds);
    if (bytes < 8 || bytes > (int)sizeof bounds || bytes % 4 ||
        ImmGetCompositionStringW(context, 4, source, sizeof source) != bytes ||
        ImmGetCompositionStringW(context, 16, attrs, sizeof attrs) != (int)n)
        return;
    int r = ImmGetCompositionStringW(context, 1, reading, sizeof reading);
    if (r <= 0 || r > (int)sizeof reading || r % 2)
        return;
    menu.total = (U)bytes / 4 - 1;
    for (U j = 0; j < menu.total; j++) {
        if (bounds[j] >= bounds[j + 1] || bounds[j + 1] > n || source[j] >= source[j + 1] ||
            source[j + 1] > (U)r / 2)
            return;
        if (attrs[bounds[j]] != 1)
            continue;
        menu.clause = j;
        menu.begin = bounds[j];
        menu.end = bounds[j + 1];
        menu.length = source[j + 1] - source[j];
        for (U i = 0; i < menu.length; i++)
            menu.reading[i] = reading[source[j] + i];
        menu.selected = list.selected;
        menu.count = list.count;
        return;
    }
}
static void choose(U id) {
    H context = ImmGetContext(window);
    CHECK(context && ImmNotifyIME(context, 0x12, 0, id), 58);
    CHECK(ImmReleaseContext(window, context), 59);
}
static U menu_hit(int x, int y) {
    if (x < Margin || x >= Margin + ChoiceWidth || y < ChoiceTop)
        return 0;
    U row = (U)(y - ChoiceTop) / ChoiceHeight;
    return row < menu.count ? ChoiceFirst + row : 0;
}
static U menu_prefix(H dc, const W *s, U n, U room) {
    U i = 0;
    while (i < n) {
        U width = (U)advance(dc, s[i]);
        if (width > room)
            break;
        room -= width;
        i++;
    }
    return i;
}
static void menu_draw(H dc) {
    label(dc, 370, 58, L"変換中", Sea);
    number(dc, 451, 58, menu.clause + 1, Ink);
    label(dc, 455, 58, L"/", Muted);
    number(dc, 490, 58, menu.total, Ink);
    // Keep the active clause in view when the composition exceeds one line.
    U start = menu.end, width = 0;
    while (start && width + (U)advance(dc, composition[start - 1]) <= 308)
        width += (U)advance(dc, composition[--start]);
    int x = Margin + 3;
    for (U i = start; i < composing; i++) {
        int w = advance(dc, composition[i]);
        if (x + w > Margin + ChoiceWidth - 2)
            break;
        int focus = i >= menu.begin && i < menu.end;
        if (focus) {
            fill(dc, x, 90, w, 21, Mint);
            fill(dc, x, 111, w, 2, Sea);
        }
        run(dc, x, 93, composition + i, 1, focus ? Sea : Ink);
        x += w;
    }
    int height = 29 + ChoiceHeight * (int)menu.count;
    fill(dc, Margin + 3, 125, ChoiceWidth, height + 1, 0xdce4e5);
    fill(dc, Margin, 122, ChoiceWidth, height + 1, Navy);
    label(dc, Margin + 11, 128, L"読み", Mint);
    run(dc, Margin + 55, 128, menu.reading, menu_prefix(dc, menu.reading, menu.length, 134), White);
    label(dc, Margin + 201, 128, L"左右で文節移動", White);
    for (U i = 0; i < menu.count; i++) {
        int y = ChoiceTop + i * ChoiceHeight;
        int on = menu.selected == i, down = active == ChoiceFirst + i;
        U bg = down ? Sand : on ? Mint : White;
        fill(dc, Margin + 1, y, ChoiceWidth - 2, ChoiceHeight, bg);
        if (on)
            fill(dc, Margin + 1, y, 4, ChoiceHeight, Sea);
        if (i && !on && !down)
            fill(dc, Margin + 12, y, ChoiceWidth - 24, 1, LineColor);
        number(dc, Margin + 27, y + 6, i + 1, on ? Sea : Muted);
        run(dc, Margin + 46, y + 6, menu.words[i],
            menu_prefix(dc, menu.words[i], menu.sizes[i], 188), Ink);
        if (on)
            label(dc, Margin + 261, y + 6, L"選択中", Sea);
    }
}

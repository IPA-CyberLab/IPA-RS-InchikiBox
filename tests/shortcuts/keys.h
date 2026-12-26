// Extra controls in the shortcuts build. Handle these in the application;
// the transport and USER32 know nothing about documents or commands.
API short GetKeyState(int);
static void navigate(U key) {
    CHECK(UpdateWindow(window), 25);
    confirm = 0;
    U anchor = book.anchor;
    int extend = GetKeyState(16) < 0;
    if (extend)
        book.anchor = book.point;
    if (GetKeyState(17) < 0 && (key == 0x23 || key == 0x24)) {
        book.anchor = book.point = key == 0x23 ? book.count : 0;
        status = 0;
    } else
        move(key);
    if (extend)
        book.anchor = anchor;
    redraw(0);
}
static void shortcut(U key) {
    switch (key) {
    case 'A':
        confirm = 0;
        status = 0;
        book.anchor = 0;
        book.point = book.count;
        redraw(0);
        return;
    case 'X':
        if (first() != last()) {
            confirm = 0;
            clipboard(2);
            redraw(1);
        }
        return;
    case 'C':
        action(Copy);
        return;
    case 'V':
        action(Paste);
        return;
    case 'Z':
        action(Undo);
        return;
    case 'S':
        action(Save);
        return;
    case 'N':
        action(New);
        return;
    }
}
static void wheel(int delta) {
    if (!delta || pressed)
        return;
    CHECK(UpdateWindow(window), 27);
    U limit = maximum(lines_used, Rows) - Rows;
    U next = delta > 0 ? maximum(scroll, 3) - 3 : minimum(limit, scroll + 3);
    if (next != scroll) {
        scroll = next;
        free_scroll = 1;
        redraw(0);
    }
}

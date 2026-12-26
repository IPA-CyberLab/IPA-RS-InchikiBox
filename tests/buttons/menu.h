// Mouse handling and the toolbar are part of the guest application.
typedef struct {
    int x, y;
} Point;
API U GetMessagePos(void);
API int GetCursorPos(Point *);
API int ScreenToClient(H, Point *);
API int ClientToScreen(H, Point *);
API H SetCapture(H);
API H GetCapture(void);
API int ReleaseCapture(void);
static U pressed, lit;
static void paint(H w);
static void toolbar(H dc) {
    static const W *const titles[] = {L"保存", L"読込", L"複写", L"貼付"};
    for (U i = 0; i < 4; i++) {
        int x = 40 * i;
        Rect face = {x + 2, 72, x + 38, 94};
        fill(dc, &face, lit == i + 1 ? 0x865122 : 0xe3e9ef);
        label(dc, x + 4, 75, titles[i], 2, lit == i + 1 ? 0xffffff : 0x483321);
    }
}
static unsigned button_input(H w, U m, Word flags, Word detail) {
    if (m == 0x215) {
        if (pressed) {
            pressed = lit = 0;
            paint(w);
        }
        return 0;
    }
    U where = GetMessagePos();
    Point p = {message.x, message.y};
    CHECK(where == ((U)p.x | ((U)p.y << 16)), 51);
    CHECK(ScreenToClient(w, &p), 52);
    CHECK((W)p.x == (W)detail && (W)p.y == (W)(detail >> 16), 53);
    unsigned which = 0;
    if (p.x >= 0 && p.x < 160 && p.y >= 72 && p.y < 94)
        which = 1 + (U)p.x / 40;
    CHECK(ClientToScreen(w, &p) && p.x == message.x && p.y == message.y, 54);
    CHECK(GetCursorPos(&p) && (U)p.x < 320 && (U)p.y < 96, 55);
    if (m == 0x201 && which) {
        CHECK((flags & 1) && !SetCapture(w) && GetCapture() == w, 56);
        pressed = lit = which;
        paint(w);
    } else if (m == 0x200 && pressed) {
        CHECK((flags & 1) && GetCapture() == w, 57);
        U next = which == pressed ? pressed : 0;
        if (lit != next) {
            lit = next;
            paint(w);
        }
    } else if (m == 0x202 && pressed) {
        U click = which == pressed;
        pressed = lit = 0;
        CHECK(!(flags & 1) && ReleaseCapture() && !GetCapture(), 58);
        if (click)
            return which;
        paint(w);
    }
    return 0;
}

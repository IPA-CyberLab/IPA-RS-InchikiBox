API int TrackPopupMenu(H, U, int, int, int, H, const Rect *);
API int TrackPopupMenuEx(H, U, int, int, H, const void *);
API int ClientToScreen(H, ProbePoint *);
enum { EditDrop = Received + 1, ColorDrop };
static void context_card(H h, U message, Word point) {
    CHECK(!inside && !context_root, 97);
    ProbePoint p = {18, 35};
    if (message == 0x205)
        p = (ProbePoint){(short)point, (short)(point >> 16)};
    CHECK(ClientToScreen(h, &p), 98);
    if (message == EditDrop) {
        context_root = edit_menu;
        // The item position arrives in WM_MENUCOMMAND after we return.
        CHECK(TrackPopupMenu(context_root, 2, p.x, p.y, 0, h, 0), 99);
    } else {
        context_root = view_menu;
        U id = TrackPopupMenuEx(context_root, 0x102, p.x, p.y, h, 0);
        if (id) {
            CHECK(id == Plum || id == Teal || id == Starred, 100);
            action(id);
        }
    }
    CHECK(!depth && !inside, 101);
    context_root = 0;
}

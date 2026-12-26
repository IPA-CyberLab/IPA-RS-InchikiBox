// The broker owns screen coordinates. A local copy is used by callbacks
// between position notifications. Dimensions never exceed an owner's slot.
typedef struct {
    int x, y;
    unsigned w, h;
} PopupBox;
static u32 pair16(unsigned a, unsigned b) {
    return (a & 0xffffu) | (b << 16);
}
static PopupBox popup_box(u32 position, u32 size) {
    return (PopupBox){(short)position, (short)(position >> 16), size & 0xffffu, size >> 16};
}
static int valid_box(PopupBox r) {
    return r.x >= -16384 && r.x <= 16383 && r.y >= -16384 && r.y <= 16383 && r.w && r.h &&
           r.w <= Width && r.h <= Height;
}
static PopupBox default_box(unsigned owner) {
    return (PopupBox){desktop ? (int)owner * Width : 0, 0, Width, Height};
}
static PopupBox popup_boxes[Clients];
static unsigned popup_shown[Clients];
static unsigned client_width(unsigned owner) {
    return popup_boxes[owner].w ? popup_boxes[owner].w : Width;
}
static unsigned client_height(unsigned owner) {
    return popup_boxes[owner].h ? popup_boxes[owner].h : Height;
}
static int allowed_box(unsigned owner, PopupBox box) {
    if (!valid_box(box))
        return 0;
    if (!desktop || workspace)
        return 1;
    PopupBox fixed = default_box(owner);
    return box.x == fixed.x && box.y == fixed.y && box.w == fixed.w && box.h == fixed.h;
}
enum {
    DesktopHandle = 0x10000,
    PopupVisible = 1,
    PopupDisabled = 2,
    RaisePopup = 4,
    LowerPopup = 8,
    ActivatePopup = 16
};
static unsigned popup_disabled[Clients], popup_top;
static unsigned hit_popup(int x, int y) {
    if (x < 0 || y < 0 || x >= Clients * Width || y >= Height)
        return Clients;
    for (unsigned j = 0; j < Clients; j++) {
        unsigned i = popup_top ^ j;
        PopupBox box = popup_boxes[i];
        if (popup_shown[i] && !popup_disabled[i] && (u32)(x - box.x) < box.w &&
            (u32)(y - box.y) < box.h)
            return i;
    }
    return Clients;
}

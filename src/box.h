// The broker owns screen coordinates. A local copy is used by callbacks
// between position notifications. A floating window may span the desktop.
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
           r.w <= (unsigned)SurfaceWidth && r.h <= (unsigned)ScreenHeight;
}
static PopupBox default_box(unsigned owner) {
    return (PopupBox){desktop ? (int)(owner % Tiles) * Width : 0, 0, Width, Height};
}
static PopupBox popup_boxes[Clients];
// A disabled, visible owner covers the apps behind its modal dialog.
static PopupBox modal_shield[Clients];
enum { PopupListCapacity = 2 * Clients };
static unsigned popup_shown[Clients];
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
    ActivatePopup = 16,
    PopupIconic = 32,
    PopupZoomed = 64,
    PopupBar = 128,
    Parked = -32000,
    IconWidth = 160,
    IconHeight = 28
};
#include "borders.h"
#include "menushape.h"
#include "menulabels.h"
static unsigned popup_disabled[Clients], popup_state[Clients];
static FrameStyle popup_styles[Clients];
static PopupBox popup_client(unsigned owner) {
    PopupBox box = popup_boxes[owner];
    if (popup_state[owner] & PopupIconic)
        return box; // parked surfaces are inaccessible to physical input
    return client_box(box, popup_styles[owner]);
}
static unsigned client_width(unsigned owner) {
    return popup_boxes[owner].w ? popup_client(owner).w : Width;
}
static unsigned client_height(unsigned owner) {
    return popup_boxes[owner].h ? popup_client(owner).h : Height;
}
static int is_parked(PopupBox box) {
    return box.x == Parked && box.y == Parked && box.w == IconWidth && box.h == IconHeight;
}
// Fixed-width data shared by the window owner and its broker. No DC,
// procedure address, or client pointer is needed to inspect a peer.
typedef struct {
    PopupBox normal_box;
    u32 min_x, min_y, max_x, max_y;
    int restore_maximized, forced_hidden;
} SavedPlacement;
enum { SavedBytes = 28, PopupInfoBytes = SavedBytes + 16, WindowClassBytes = 12 };
static SavedPlacement initial_placement(PopupBox normal) {
    return (SavedPlacement){normal, ~0u, ~0u, ~0u, ~0u, 0, 0};
}
static void pack_placement(u8 *p, SavedPlacement a) {
    encode(p, 4, pair16(a.normal_box.x, a.normal_box.y));
    encode(p + 4, 4, pair16(a.normal_box.w, a.normal_box.h));
    encode(p + 8, 4, a.min_x);
    encode(p + 12, 4, a.min_y);
    encode(p + 16, 4, a.max_x);
    encode(p + 20, 4, a.max_y);
    encode(p + 24, 4, a.restore_maximized | (a.forced_hidden << 1));
}
static int unpack_placement(const u8 *p, SavedPlacement *out) {
    PopupBox box = popup_box(decode(p, 4), decode(p + 4, 4));
    u32 flags = decode(p + 24, 4);
    if (!box.w || !box.h || flags > 3)
        return 0;
    *out = (SavedPlacement){
        box,       decode(p + 8, 4), decode(p + 12, 4), decode(p + 16, 4), decode(p + 20, 4),
        flags & 1, flags >> 1};
    return 1;
}
// Keep a permutation even for absent windows. Creation promotes the
// new owner. Raising/lowering one window preserves every other pair.
static unsigned popup_order[Clients] = {0, 1, 2, 3, 4};
static void order_popup(unsigned owner, int front) {
    unsigned rank = 0;
    while (rank < Clients && popup_order[rank] != owner)
        rank++;
    if (rank == Clients)
        fail("popup outside desktop", owner);
    if (front) {
        for (; rank; rank--)
            popup_order[rank] = popup_order[rank - 1];
    } else {
        for (; rank + 1 < Clients; rank++)
            popup_order[rank] = popup_order[rank + 1];
    }
    popup_order[rank] = owner;
}
static unsigned hit_popup(int x, int y) {
    if (x < 0 || y < 0 || x >= ScreenWidth || y >= ScreenHeight)
        return Clients;
    for (unsigned j = 0; j < Clients; j++) {
        unsigned i = popup_order[j];
        PopupBox box = popup_boxes[i];
        if (popup_shown[i] && !popup_disabled[i] && (u32)(x - box.x) < box.w &&
            (u32)(y - box.y) < box.h)
            return i;
        box = modal_shield[i];
        if ((u32)(x - box.x) < box.w && (u32)(y - box.y) < box.h)
            return Clients;
    }
    return Clients;
}

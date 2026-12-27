// Keep window coordinates and drawable coordinates separate on both sides
// of the pipe. All style and position fields on the wire are Windows-sized.
enum {
    StylePopup = 0x80000000u,
    StyleVisible = 0x10000000,
    StyleDisabled = 0x08000000,
    ClipSiblings = 0x04000000,
    ClipChildren = 0x02000000,
    StyleBorder = 0x00800000,
    DialogBorder = 0x00400000,
    StyleCaption = StyleBorder | DialogBorder,
    SystemMenu = 0x00080000,
    SizingBorder = 0x00040000,
    MinimizeBox = 0x00020000,
    MaximizeBox = 0x00010000,
    StandardWindow = StyleCaption | SystemMenu | SizingBorder | MinimizeBox | MaximizeBox,
    ModalBorder = 1,
    ToolWindow = 0x80,
    WindowEdge = 0x100,
    ClientEdge = 0x200,
    StaticEdge = 0x20000,
    BarePopup = StylePopup | ClipSiblings
};
enum {
    LogicalDpi = 96,
    SizeFrame = 4,
    PaddedBorder = 4,
    TotalFrame = SizeFrame + PaddedBorder,
    TrackMargin = 2 * (TotalFrame + 2)
};
typedef struct {
    u32 style, extended;
    unsigned bar;
} FrameStyle;
typedef struct {
    unsigned edge, caption;
} Insets;
static int has_caption(u32 style) {
    return (style & StyleCaption) == StyleCaption;
}
static int framed_style(FrameStyle f) {
    return f.bar || (f.style & (StyleCaption | SizingBorder)) ||
           (f.extended & (ModalBorder | WindowEdge | ClientEdge | StaticEdge));
}
static int accepts_frame(FrameStyle f) {
    if ((f.style & ~(StylePopup | ClipSiblings | ClipChildren | StandardWindow)) ||
        (f.extended & ~(ModalBorder | ToolWindow | WindowEdge | ClientEdge | StaticEdge)))
        return 0;
    if (!(f.style & StylePopup) && !has_caption(f.style))
        return 0;
    return SeparatePlanes || !framed_style(f);
}
static FrameStyle frame_style(u32 style, u32 ex) {
    style = (style & ~(StyleVisible | StyleDisabled)) | ClipSiblings;
    if (!(style & StylePopup))
        style |= StyleCaption;
    if ((style & (SizingBorder | DialogBorder)) || (ex & ModalBorder))
        ex |= WindowEdge;
    else
        ex &= ~WindowEdge;
    return (FrameStyle){style, ex, 0};
}
// The title, padding, resize frame and menu bar have independent rounding
// and minimum sizes. Only use positive inputs already bounded by the caller.
static unsigned metric_px(unsigned px, unsigned dpi) {
    return (px * dpi + LogicalDpi / 2) / LogicalDpi;
}
static unsigned size_pixels(unsigned dpi) {
    unsigned grip = metric_px(1, dpi);
    return 3 + (grip ? grip : 1);
}
static unsigned border_pixels(unsigned dpi) {
    return size_pixels(dpi) + metric_px(PaddedBorder, dpi);
}
static unsigned title_height(unsigned dpi) {
    return metric_px(22, dpi) + 1;
}
static unsigned menu_height(unsigned dpi) {
    return metric_px(19, dpi) + 1;
}
static Insets scaled_insets(FrameStyle f, unsigned dpi) {
    int caption = has_caption(f.style);
    unsigned edge = 0;
    if (caption || (f.style & SizingBorder)) {
        edge = border_pixels(dpi);
        if (!(f.extended & ModalBorder)) {
            if (!(f.style & StyleCaption))
                edge--;
            if (f.extended & StaticEdge)
                edge--;
        }
    } else if (f.extended & StaticEdge && !(f.extended & ModalBorder))
        edge = (f.style & StyleCaption) ? 2 : 1;
    else if ((f.style & DialogBorder) || (f.extended & ModalBorder))
        edge = 3;
    else if (f.style & StyleBorder)
        edge = 1;
    if (f.extended & ClientEdge)
        edge += 2;
    return (Insets){edge, caption ? title_height(dpi) : 0};
}
static Insets frame_insets(FrameStyle f) {
    return scaled_insets(f, LogicalDpi);
}
// WS_EX_CLIENTEDGE takes space inside the non-client frame. It never
// changes maximized placement, the caption or the sizing grips.
static Insets outside_frame(FrameStyle f) {
    f.extended &= ~ClientEdge;
    return frame_insets(f);
}
static PopupBox inset_box(PopupBox outer, Insets pad) {
    unsigned dx = 2 * pad.edge, dy = dx + pad.caption;
    return (PopupBox){(int)((u32)outer.x + pad.edge), (int)((u32)outer.y + pad.edge + pad.caption),
                      outer.w > dx ? outer.w - dx : 0, outer.h > dy ? outer.h - dy : 0};
}
static PopupBox client_box(PopupBox outer, FrameStyle f) {
    Insets inset = outside_frame(f);
    if (f.bar)
        inset.caption += menu_height(LogicalDpi);
    PopupBox inner = inset_box(outer, inset);
    if ((f.extended & ClientEdge) && inner.w >= 4 && inner.h >= 4)
        inner = inset_box(inner, (Insets){2, 0});
    return inner;
}
static int valid_outer(PopupBox outer, FrameStyle f) {
    if (!framed_style(f))
        return valid_box(outer);
    if (outer.x < -16384 || outer.x > 16383 || outer.y < -16384 || outer.y > 16383)
        return 0;
    // A caption can consume the entire height. Retain a valid row
    // stride, while exposing no rows to the drawing operations.
    PopupBox client = client_box(outer, f);
    if (!outer.h)
        return 0;
    if (!client.h)
        client.h = 1;
    return valid_box(client);
}
static int accepts_outer(unsigned owner, PopupBox outer, FrameStyle f) {
    return framed_style(f) ? SeparatePlanes && valid_outer(outer, f) : allowed_box(owner, outer);
}
enum {
    HitNowhere = 0,
    HitClient = 1,
    HitTitle = 2,
    HitSystem = 3,
    HitMenu = 5,
    HitMinimum = 8,
    HitMaximum = 9,
    HitLeft = 10,
    HitRight = 11,
    HitTop = 12,
    HitTopLeft = 13,
    HitTopRight = 14,
    HitBottom = 15,
    HitBottomLeft = 16,
    HitBottomRight = 17,
    HitBorder = 18,
    HitClose = 20
};
static int title_count(FrameStyle f) {
    if (!(f.style & SystemMenu))
        return 0;
    if (f.extended & ToolWindow)
        return 1;
    return f.style & (MinimizeBox | MaximizeBox) ? 3 : 1;
}
static int title_span(FrameStyle f) {
    return f.extended & ToolWindow ? 22 : 36;
}
static int button_code(int index) {
    return index == 0 ? HitClose : index == 1 ? HitMaximum : HitMinimum;
}
static int button_enabled(FrameStyle f, int hit) {
    if (hit == HitMinimum)
        return !!(f.style & MinimizeBox);
    if (hit == HitMaximum)
        return !!(f.style & MaximizeBox);
    return (hit == HitClose && (f.style & SystemMenu));
}
// The classic hit rectangles returned by DefWindowProc are independent
// of the broker's artwork. Their end coordinates are exclusive.
static int title_hit(FrameStyle f, Insets pad, int zoom, int w, int x, int y) {
    int edge = pad.edge, height = pad.caption - 1;
    int tool = !!(f.extended & ToolWindow), count = title_count(f);
    if (count && y >= edge && y < edge + height && x >= edge && x < w - edge) {
        int right = w - edge - x, span = title_span(f);
        if (right < span)
            return HitClose;
        if (count == 3) {
            int width = span - 3;
            if (right < span + width)
                return HitMaximum;
            if (right >= span + width + 2 && right < span + 2 * width + 2)
                return HitMinimum;
        }
        if (!(f.extended & (ToolWindow | ModalBorder)) &&
            x - edge < (int)menu_height(LogicalDpi) - 1)
            return HitSystem;
    }
    if (!(f.style & SizingBorder) || zoom)
        return HitTitle;
    int strip = edge, corner = edge + height / 2;
    if (tool) {
        int rim = SizeFrame - 1;
        corner -= SizeFrame;
        if (y < rim)
            return x < corner ? HitTopLeft : x > w - corner ? HitTopRight : HitTop;
        strip = edge - y > rim ? edge - y : rim;
        if (x < strip || x >= w - strip) {
            if (y < corner + 2)
                return x < strip ? HitTopLeft : HitTopRight;
            return x < strip ? HitLeft : HitRight;
        }
    } else {
        if (y <= edge)
            return x < corner ? HitTopLeft : x > w - corner ? HitTopRight : HitTop;
        if (y == edge + height)
            return x < corner ? HitLeft : x > w - corner ? HitRight : HitTitle;
        if (x < strip || x >= w - strip)
            return x < strip ? HitLeft : HitRight;
    }
    return HitTitle;
}
static int frame_hit(FrameStyle f, PopupBox box, int zoom, int x, int y) {
    if ((u32)x - (u32)box.x >= box.w || (u32)y - (u32)box.y >= box.h)
        return HitNowhere;
    PopupBox client = client_box(box, f);
    int inside = (u32)x - (u32)client.x < client.w && (u32)y - (u32)client.y < client.h;
    x -= box.x;
    y -= box.y;
    Insets pad = outside_frame(f);
    int w = (int)box.w, h = (int)box.h, edge = pad.edge;
    int side = x < edge || x >= w - edge;
    if (pad.caption && y < edge + (int)pad.caption)
        return title_hit(f, pad, zoom, w, x, y);
    if (f.bar && !side && y >= edge && y < h - edge &&
        y < edge + (int)(pad.caption + menu_height(LogicalDpi)))
        return HitMenu;
    if (inside)
        return HitClient;
    if (!(f.style & SizingBorder)) {
        if (pad.caption) {
            int rim = SizeFrame - 1;
            if (y > h - rim || x < rim || x > w - rim)
                return HitBorder;
            // Fixed frames have an inner side band below the caption.
            // Observed at 96 dpi, independent of window size and position.
            int gap = (f.extended & ToolWindow) ? 1 : 4 * (int)pad.caption;
            int narrow = (f.extended & ToolWindow) ? edge + 1 : edge - 1;
            if (y >= h - edge ||
                (y >= edge + (int)pad.caption + gap && (x < narrow || x > w - narrow)))
                return HitClient;
        }
        return HitBorder;
    }
    if (!pad.caption) {
        int corner = edge + (int)title_height(LogicalDpi) - 1;
        int top = y < corner, bottom = y >= h - corner;
        if (side)
            return x < edge ? (top      ? HitTopLeft
                               : bottom ? HitBottomLeft
                                        : HitLeft)
                            : (top      ? HitTopRight
                               : bottom ? HitBottomRight
                                        : HitRight);
        if (y < edge || y >= h - edge) {
            if (x < corner)
                return y < edge ? HitTopLeft : HitBottomLeft;
            if (x >= w - corner)
                return y < edge ? HitTopRight : HitBottomRight;
            return y < edge ? HitTop : HitBottom;
        }
    } else if (y >= h - edge) {
        int corner = edge + (int)pad.caption / 2 - 1;
        if (y == h - edge && (x <= edge || x >= w - edge))
            return x <= edge ? HitLeft : HitRight;
        return x < corner ? HitBottomLeft : x > w - corner ? HitBottomRight : HitBottom;
    }
    if (side)
        return x < edge ? HitLeft : HitRight;
    return HitBorder;
}

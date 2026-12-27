// DLGTEMPLATE and DLGTEMPLATEEX contain no host pointers. Decode and
// copy every string before creating a window or calling guest code.
#include "uiwords.h"
enum {
    DialogMaxBytes = 64 * 1024,
    DsAbsolute = 1,
    Ds3dLook = 4,
    DsModalFrame = 0x80,
    DsCenter = 0x800
};
typedef struct {
    u32 style, extended, id;
    int x, y, w, h;
    WindowClass *klass;
    u16 title[64];
} DialogPart;
typedef struct {
    DialogPart root, children[ChildLimit];
    unsigned count;
} DialogTemplate;
static int dialog_string(UiStream *r, u16 *buffer) {
    for (unsigned i = 0; i < 64; i++) {
        u32 ch;
        if (!template_value(r, 2, &ch))
            return 0;
        if (!i && ch == 0xffff)
            return error(50); // icon or another ordinal resource
        buffer[i] = ch;
        if (!ch)
            return 1;
    }
    return error(206);
}
static WindowClass *template_class(UiStream *r) {
    u32 value;
    if (!template_value(r, 2, &value))
        return 0;
    if (value == 0xffff) {
        if (!template_value(r, 2, &value))
            return 0;
        static const unsigned classes[] = {ButtonClass, EditClass, StaticClass,
                                           ListClass,   0,         ComboClass};
        unsigned ordinal = value - 0x80;
        if (ordinal < sizeof classes / sizeof classes[0] && classes[ordinal])
            return system_classes + classes[ordinal] - 1;
    } else {
        r->pos -= 2;
        u16 name[64];
        if (!dialog_string(r, name))
            return 0;
        for (unsigned i = 0; i < SystemClassCount; i++)
            if (system_classes[i].kind != DialogClass && class_equals(name, system_classes[i].name))
                return system_classes + i;
    }
    error(1407);
    return 0;
}
static int dialog_styles(UiStream *r, DialogPart *item) {
    if (r->extended) {
        u32 help;
        if (!template_value(r, 4, &help))
            return 0;
        if (help)
            return error(50);
        return template_value(r, 4, &item->extended) && template_value(r, 4, &item->style);
    }
    return template_value(r, 4, &item->style) && template_value(r, 4, &item->extended);
}
static int dialog_coords(UiStream *r, DialogPart *item) {
    u32 x, y, w, h;
    if (!template_value(r, 2, &x) || !template_value(r, 2, &y) || !template_value(r, 2, &w) ||
        !template_value(r, 2, &h))
        return 0;
    item->x = (short)x;
    item->y = (short)y;
    item->w = (short)w;
    item->h = (short)h;
    return (item->w > 0 && item->h > 0) || error(13);
}
static int parse_dialog(UiStream r, DialogTemplate *out) {
    if (r.length > DialogMaxBytes)
        return error(13);
    if (!r.data && (!r.base || (r.base & 3) || r.base > ~0ul - r.length))
        return error(87);
    u32 first, count, menu, klass;
    if (!template_value(&r, 4, &first))
        return 0;
    r.extended = first >> 16 == 0xffff;
    if (!r.extended)
        r.pos = 0;
    else if ((u16)first != 1)
        return error(13);
    DialogPart *p = &out->root;
    if (!dialog_styles(&r, p) || !template_value(&r, 2, &count) || !dialog_coords(&r, p) ||
        !template_value(&r, 2, &menu) || !template_value(&r, 2, &klass))
        return 0;
    if (count > ChildLimit)
        return error(8);
    if (menu || klass || (p->style & 0xffffu & ~(DsAbsolute | Ds3dLook | DsModalFrame | DsCenter)))
        return error(50);
    if (!dialog_string(&r, p->title))
        return 0;
    out->count = count;
    for (unsigned i = 0; i < count; i++) {
        r.pos = (r.pos + 3) & ~3u;
        DialogPart *child = out->children + i;
        if (!dialog_styles(&r, child) || !dialog_coords(&r, child) ||
            !template_value(&r, r.extended ? 4 : 2, &child->id))
            return 0;
        if (!r.extended && child->id == 0xffff)
            child->id = ~0u;
        child->klass = template_class(&r);
        u32 extra;
        if (!child->klass || !dialog_string(&r, child->title) || !template_value(&r, 2, &extra))
            return 0;
        if (extra)
            return error(50);
    }
    return 1;
}

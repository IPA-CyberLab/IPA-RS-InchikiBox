// RT_MENU uses UTF-16 in both variants. Never cast the variable-length
// template to a host struct. Resource templates are confined to one
// validated data entry, indirect templates to readable guest memory.
typedef struct {
    const u8 *data;
    u64 base;
    u32 pos, length;
    int extended;
} MenuStream;
static int template_value(MenuStream *s, unsigned bytes, u32 *value) {
    if (s->pos > s->length || bytes > s->length - s->pos)
        return error(13);
    const u8 *p =
        s->data ? s->data + s->pos : resolve_address(s->base + s->pos, bytes, R, OptionalRead);
    if (!p)
        return error(998);
    *value = decode(p, bytes);
    s->pos += bytes;
    return 1;
}
static int template_label(MenuStream *s, AppItem *item) {
    for (;;) {
        u32 unit;
        if (!template_value(s, 2, &unit))
            return 0;
        if (!unit)
            return 1;
        if (item->length + 2 > sizeof item->text)
            return error(206);
        encode(item->text + item->length, 2, unit);
        item->length += 2;
    }
}
static int template_items(MenuStream *s, AppMenu *m) {
    // Each recursion consumes a distinct slot before descent. Items
    // are attached immediately so rollback can reclaim a partial tree.
    for (;;) {
        if (m->count == AppRows)
            return error(8);
        AppItem *p = &m->item[m->count++];
        u32 flags;
        int submenu;
        if (s->extended) {
            if (!template_value(s, 4, &p->kind) || !template_value(s, 4, &p->state) ||
                !template_value(s, 4, &p->code) || !template_value(s, 2, &flags))
                return 0;
            if (flags & ~0x81u || p->kind & ~(MenuSeparator | MenuRadio) ||
                p->state & ~(MenuDim | MenuChecked | MenuDefault))
                return error(50);
            submenu = flags & 1;
        } else {
            if (!template_value(s, 2, &flags))
                return 0;
            if (flags & ~(0x80 | MenuPopup | MenuDim | MenuChecked | MenuSeparator))
                return error(50);
            submenu = flags & MenuPopup;
            if (!submenu && !template_value(s, 2, &p->code))
                return 0;
            p->state = flags & (MenuDim | MenuChecked);
            p->kind = flags & MenuSeparator;
        }
        if (!template_label(s, p))
            return 0;
        if (s->extended)
            s->pos = (s->pos + 3) & ~3u;
        if (!submenu && !p->length && !p->code)
            p->kind |= MenuSeparator;
        if (p->kind & MenuSeparator) {
            if (submenu)
                return error(13);
            p->length = 0;
            p->state |= MenuDim;
        }
        if (submenu) {
            p->sub = create_app_menu(1);
            if (!p->sub)
                return 0;
            AppMenu *child = app_menu(p->sub);
            child->parent = m->handle;
            // Standard templates omit the popup ID. GetMenuItemInfo
            // exposes the low word pair of the submenu handle instead.
            if (!s->extended)
                p->code = (u32)p->sub;
            if ((s->extended && !template_value(s, 4, &child->context)) ||
                !template_items(s, child))
                return 0;
        }
        if (flags & 0x80)
            return 1;
    }
}
static u64 parse_menu(MenuStream s) {
    if (!s.data && (!s.base || s.base > ~0ul - s.length))
        return error(87);
    u32 version, offset, context = 0;
    if (!template_value(&s, 2, &version) || !template_value(&s, 2, &offset))
        return 0;
    if (version > 1)
        return error(50);
    s.extended = version;
    if (version) {
        if (offset < 4 || (offset & 3))
            return error(13);
        if (!template_value(&s, 4, &context))
            return 0;
    } else if (offset & 1)
        return error(13);
    s.pos = 4 + offset;
    u64 token = create_app_menu(0);
    if (!token)
        return 0;
    AppMenu *bar = app_menu(token);
    // The root MENUEX help ID is not exposed by GetMenuContextHelpId.
    // Keep the per-popup help IDs read in template_items.
    if (template_items(&s, bar))
        return token;
    free_menu_tree(bar);
    return 0;
}

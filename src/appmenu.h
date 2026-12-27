static void erase_menu_item(AppMenu *m, u32 i, int destroy) {
    AppMenu *sub = menu_object(m->item[i].sub);
    if (sub) {
        sub->parent = 0;
        if (destroy || sub->retired)
            free_menu_tree(sub);
    }
    for (; i + 1 < m->count; i++)
        m->item[i] = m->item[i + 1];
    memset(m->item + --m->count, 0, sizeof *m->item);
}
static int destroy_app_menu(AppMenu *m) {
    if (window.hwnd && window.control == m->handle)
        return error(170);
    if (m->parent)
        m->retired = 1;
    else
        free_menu_tree(m);
    return 1;
}
// By-command lookups visit submenus in display order. Positions are
// always relative to the named menu, including separator positions.
static AppItem *locate_command(AppMenu **owner, u32 key, int position) {
    AppMenu *m = *owner;
    if (position)
        return key < m->count ? m->item + key : 0;
    for (unsigned i = 0; i < m->count; i++) {
        AppItem *item = m->item + i;
        AppMenu *child = app_menu(item->sub);
        if (child) {
            AppItem *nested = locate_command(&child, key, 0);
            if (nested) {
                *owner = child;
                return nested;
            }
        } else if (item->code == key)
            return item;
    }
    return 0;
}
static void clear_default(AppMenu *m) {
    for (unsigned i = 0; i < m->count; i++)
        m->item[i].state &= ~MenuDefault;
}
static u32 app_default(AppMenu *m, int position, u32 flags) {
    for (unsigned i = 0; i < m->count; i++) {
        AppItem *p = m->item + i;
        if (!(p->state & MenuDefault))
            continue;
        if ((p->state & MenuDim) && !(flags & 1))
            return ~0u;
        AppMenu *sub = app_menu(p->sub);
        if ((flags & 2) && sub) {
            u32 nested = app_default(sub, position, flags);
            if (nested != ~0u)
                return nested;
        }
        return position ? i : p->code;
    }
    return ~0u;
}
static int set_app_label(AppItem *p, u64 text) {
    p->length = 0;
    return !text || guest_text(&text, 1, p->text, sizeof p->text, &p->length);
}
static u32 read_app_label(AppItem *p, u64 addr, u32 size) {
    unsigned length = p->length / 2;
    if (!addr || !size)
        return length;
    if (length >= size)
        length = size - 1;
    u8 *to = access_at(addr, 2 * (length + 1), W);
    memcpy(to, p->text, 2 * length);
    to[2 * length] = to[2 * length + 1] = 0;
    return length;
}
static int item_by_struct(AppItem *p, u64 addr, int write) {
    u32 size = load(addr, 4);
    if (size != 80 && size != 72)
        return error(87);
    u8 *b = access_at(addr, size, write ? R : R | W);
    u32 flags = decode(b + 4, 4);
    if (flags & ~(ReadMenuState | ReadMenuId | ReadSubMenu | ReadMenuChecks | ReadMenuData |
                  ReadMenuString | ReadMenuBitmap | ReadMenuType))
        return error(50);
    if (!p)
        return error(ItemNotFound);
    if (write) {
        if (flags & ReadMenuType)
            p->kind = decode(b + 8, 4);
        if (flags & ReadMenuState)
            p->state = decode(b + 12, 4);
        if (flags & ReadMenuId)
            p->code = decode(b + 16, 4);
        if (flags & ReadSubMenu)
            p->sub = decode(b + 24, 8);
        if ((flags & ReadMenuChecks) && (decode(b + 32, 8) || decode(b + 40, 8)))
            return error(50);
        if (flags & ReadMenuData)
            p->data = decode(b + 48, 8);
        if ((flags & ReadMenuBitmap) && size == 80 && decode(b + 72, 8))
            return error(50);
        if (p->kind & ~(MenuRadio | MenuSeparator) ||
            p->state & ~(MenuChecked | MenuDim | MenuDefault))
            return error(50);
        if ((flags & ReadMenuString) && !set_app_label(p, decode(b + 56, 8)))
            return 0;
        return 1;
    }
    if (flags & ReadMenuType)
        encode(b + 8, 4, p->kind);
    if (flags & ReadMenuState)
        encode(b + 12, 4, p->state);
    if (flags & ReadMenuId)
        encode(b + 16, 4, p->code);
    if (flags & ReadSubMenu)
        encode(b + 24, 8, p->sub);
    if (flags & ReadMenuChecks)
        memset(b + 32, 0, 16);
    if (flags & ReadMenuData)
        encode(b + 48, 8, p->data);
    if (flags & ReadMenuString) {
        u32 capacity = decode(b + 64, 4);
        u32 n = read_app_label(p, decode(b + 56, 8), capacity);
        if (!capacity)
            encode(b + 56, 8, 0);
        encode(b + 64, 4, n);
    }
    if (size == 80 && (flags & ReadMenuBitmap))
        encode(b + 72, 8, 0);
    return 1;
}
// Build the replacement first. An invalid descendant, unsupported
// resource or bad string cannot leave any part of the tree modified.
static int write_app_item(AppMenu *m, unsigned id, const u64 *a) {
    int append = id == ApiAppendMenuW,
        structured = id == ApiInsertMenuItemW || id == ApiSetMenuItemInfoW;
    int insert = append || id == ApiInsertMenuW || id == ApiInsertMenuItemW;
    u32 flags = append ? a[1] : a[2], key = append ? ~0u : (u32)a[1];
    int position = append || (structured ? flags != 0 : (flags & MenuPosition) != 0);
    AppItem *old = locate_command(&m, key, position);
    if (!old && !insert)
        return error(ItemNotFound);
    if (insert && m->count == AppRows)
        return error(8);
    u32 at = old ? (unsigned)(old - m->item) : m->count;
    u64 replaced = insert ? 0 : old->sub;
    AppItem next = {0};
    if (structured) {
        if (!insert)
            next = *old;
        if (!item_by_struct(&next, a[3], 1))
            return 0;
    } else {
        if (flags & ~(MenuPosition | MenuChecked | MenuDim | MenuSeparator | MenuPopup))
            return error(50);
        u64 value = append ? a[2] : a[3], text = append ? a[3] : a[4];
        next.state = flags & (MenuChecked | MenuDim);
        if (!insert) {
            next.state |= old->state & MenuDefault;
            next.sub = old->sub;
        }
        next.kind = flags & MenuSeparator;
        if (flags & MenuPopup) {
            next.sub = value;
            if (!value)
                return error(InvalidMenu);
        } else
            next.code = value;
        if (!text && !(flags & MenuPopup))
            next.kind |= MenuSeparator;
        if (!(next.kind & MenuSeparator) && !set_app_label(&next, text))
            return 0;
    }
    if (next.kind & MenuSeparator) {
        if (next.sub)
            return error(87);
        next.state |= MenuDim;
        next.length = 0;
    }
    AppMenu *sub = next.sub == replaced ? menu_object(replaced) : app_menu(next.sub);
    if (next.sub) {
        if (!sub)
            return error(InvalidMenu);
        if ((window.hwnd && window.control == next.sub) || (sub->parent && next.sub != replaced))
            return error(87);
        for (AppMenu *p = m; p; p = menu_object(p->parent))
            if (p == sub)
                return error(87);
    }
    if (replaced && replaced != next.sub) {
        AppMenu *former = menu_object(replaced);
        former->parent = 0;
        if (!structured || former->retired)
            free_menu_tree(former);
    }
    if (sub)
        sub->parent = m->handle;
    if (insert) {
        for (unsigned i = m->count; i > at; i--)
            m->item[i] = m->item[i - 1];
        ++m->count;
    }
    if (next.state & MenuDefault)
        clear_default(m);
    m->item[at] = next;
    return 1;
}
// MENUINFO is 40 bytes on both supported Windows ABIs. Only a null
// background brush is supported. Handle-sized menu data stays opaque.
static void update_menu_info(AppMenu *m, const u8 *b, u32 flags) {
    if (flags & 1)
        m->height = decode(b + 12, 4);
    if (flags & 4)
        m->context = decode(b + 24, 4);
    if (flags & 8)
        m->data = decode(b + 32, 8);
    if (flags & 16)
        m->style = decode(b + 8, 4);
    if (flags & 0x80000000u)
        for (unsigned i = 0; i < m->count; i++) {
            AppMenu *sub = app_menu(m->item[i].sub);
            if (sub)
                update_menu_info(sub, b, flags);
        }
}
static int app_menu_info(AppMenu *m, u64 address, int write) {
    if (!address || load(address, 4) != 40)
        return error(87);
    u8 *b = access_at(address, 40, write ? R : R | W);
    u32 flags = decode(b + 4, 4);
    if (flags & ~(31u | (write ? 0x80000000u : 0)))
        return error(50);
    if (write) {
        if (((flags & 2) && decode(b + 16, 8)) ||
            ((flags & 16) && (decode(b + 8, 4) & ~0x08000000u)))
            return error(50);
        update_menu_info(m, b, flags);
    } else {
        if (flags & 1)
            encode(b + 12, 4, m->height);
        if (flags & 2)
            encode(b + 16, 8, 0);
        if (flags & 4)
            encode(b + 24, 4, m->context);
        if (flags & 8)
            encode(b + 32, 8, m->data);
        if (flags & 16)
            encode(b + 8, 4, m->style);
    }
    return 1;
}
static int check_app_group(AppMenu *m, const u64 *a) {
    u32 first = a[1], last = a[2], id = a[3], position = a[4] & MenuPosition;
    int found = 0;
    for (unsigned i = 0; i < m->count; i++) {
        AppItem *p = m->item + i;
        u32 key = position ? i : p->code;
        if (key < first || key > last || p->kind & MenuSeparator)
            continue;
        if (key == id) {
            p->kind |= MenuRadio;
            p->state |= MenuChecked;
            found = 1;
        } else {
            p->kind &= ~MenuRadio;
            p->state &= ~MenuChecked;
        }
    }
    return found;
}
static u64 app_menu_api(AppMenu *m, unsigned id, const u64 *a) {
    switch (id) {
    case ApiIsMenu:
        return 1;
    case ApiDestroyMenu:
        return destroy_app_menu(m);
    case ApiAppendMenuW:
    case ApiInsertMenuW:
    case ApiInsertMenuItemW:
    case ApiSetMenuItemInfoW:
    case ApiModifyMenuW:
        return write_app_item(m, id, a);
    case ApiCheckMenuRadioItem:
        return check_app_group(m, a);
    case ApiGetMenuInfo:
    case ApiSetMenuInfo:
        return app_menu_info(m, a[1], id == ApiSetMenuInfo);
    case ApiGetMenuItemCount:
        return m->count;
    case ApiGetMenuDefaultItem:
        return app_default(m, (u32)a[1] != 0, a[2]);
    case ApiGetMenuItemID:
        if ((u32)a[1] >= m->count)
            return menu_fail(~0u, 87);
        return m->item[(u32)a[1]].sub ? ~0u : m->item[(u32)a[1]].code;
    case ApiGetSubMenu:
        return (u32)a[1] < m->count ? m->item[(u32)a[1]].sub : 0;
    default:
        break;
    }
    u32 key = a[1], flags = id == ApiGetMenuStringW ? a[4] : a[2];
    int by_position = (id == ApiSetMenuDefaultItem || id == ApiGetMenuItemInfoW)
                          ? flags != 0
                          : (flags & MenuPosition) != 0;
    AppMenu *root = m;
    AppItem *p = locate_command(&m, key, by_position);
    if (id == ApiGetMenuItemInfoW)
        return item_by_struct(p, a[3], 0);
    if (id == ApiSetMenuDefaultItem) {
        clear_default(root);
        if (key == ~0u)
            return 1;
        if (!p || root != m || p->kind & MenuSeparator)
            return 0;
        p->state |= MenuDefault;
        return 1;
    }
    if (!p) {
        if (id == ApiGetMenuStringW) {
            if (a[2] && (int)a[3] > 0)
                save(a[2], 2, 0);
            return error(ItemNotFound);
        }
        return id == ApiGetMenuState || id == ApiCheckMenuItem || id == ApiEnableMenuItem ? ~0u : 0;
    }
    switch (id) {
    case ApiGetMenuStringW:
        if ((int)a[3] < 0)
            return error(87);
        return read_app_label(p, a[2], (u32)a[3]);
    case ApiEnableMenuItem:
    case ApiCheckMenuItem: {
        u32 mask = id == ApiEnableMenuItem ? MenuDim : MenuChecked, previous = p->state & mask;
        p->state = (p->state & ~mask) | (flags & mask);
        return previous;
    }
    case ApiGetMenuState: {
        u32 state = p->state | p->kind;
        AppMenu *sub = app_menu(p->sub);
        return sub ? ((state & 255) | MenuPopup | (sub->count << 8)) : state;
    }
    case ApiDeleteMenu:
    case ApiRemoveMenu:
        erase_menu_item(m, (u32)(p - m->item), id == ApiDeleteMenu);
        return 1;
    default:
        return error(50);
    }
}

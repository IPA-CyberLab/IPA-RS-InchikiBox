// The pipe determines the process slot. Moving (rather than duplicating)
// the owner's pending region preserves the broker's region reference counts.
// Child DC slots are never reused until the owner's controls return.
static DeskWindow suspended[Clients];
static Region saved_root[Clients];
static void abandon_owner(unsigned owner) {
    if (frames) {
        replace_region(saved_root + owner, 0);
        frames->modal[owner] = frames->saved_views[owner] = 0;
    }
    suspended[owner] = (DeskWindow){0};
    backgrounds[owner] = (OwnerSurface){0};
    modal_shield[owner] = (PopupBox){0};
}
static u32 suspend_owner(unsigned owner, u64 hwnd, unsigned thread, u32 children_mask) {
    DeskWindow *w = desk + owner;
    if (w->id != hwnd || w->thread != guest_tid(guest_pid(owner), thread))
        return 5;
    if (suspended[owner].id || !popup_disabled[owner] || (popup_state[owner] & PopupIconic) ||
        frames->open_views[owner] || frames->views[owner][0].painting || sent[owner].sender ||
        sent[owner].issued || capture_owner == owner + 1 || shown_menu.owner == owner + 1 ||
        dropped.owner == owner + 1 || (transients && transients[owner].view))
        return 170;
    unsigned stride = surface_stride(owner), height = client_height(owner);
    if (stride > (frames->plane_bytes >> !!headless) / (height ? height : 1))
        return 8;
    u8 *pixels = plane_at(frames->visible, owner);
    if (headless) {
        // The upper half of this single bank is now the owner's image.
        pixels += frames->plane_bytes / 2;
        memcpy(pixels, plane_at(frames->painted, owner), stride * height);
    }
    backgrounds[owner] = (OwnerSurface){.box = popup_boxes[owner],
                                        .style = popup_styles[owner],
                                        .state = popup_state[owner],
                                        .stride = stride,
                                        .dimmed = close_dimmed[owner],
                                        .shown = popup_shown[owner],
                                        .presented = presented[owner],
                                        .pixels = pixels,
                                        .title = titles[owner],
                                        .bar = window_bars[owner],
                                        .caret = published_carets[owner]};
    published_carets[owner] = (PublishedCaret){0};
    if (workspace && presented[owner] && popup_shown[owner])
        modal_shield[owner] = popup_boxes[owner];
    suspended[owner] = *w;
    *w = (DeskWindow){0};
    saved_root[owner] = frames->views[owner][0].update;
    frames->views[owner][0].update = (Region){0};
    frames->saved_views[owner] = (u64)children_mask << 1;
    frames->modal[owner] = 1;
    frames->stride[owner] = 0;
    popup_boxes[owner] = (PopupBox){0};
    popup_styles[owner] = (FrameStyle){0};
    popup_disabled[owner] = popup_shown[owner] = presented[owner] = 0;
    popup_state[owner] = close_dimmed[owner] = titles[owner].count = 0;
    window_bars[owner] = (MenuLabels){0};
    // The saved client is a static image while its modal dialog is active.
    if (modal_shield[owner].w && (backgrounds[owner].caret.drawn.flags & CaretShown))
        send_workspace();
    return 0;
}
static u32 restore_owner(unsigned owner, u64 hwnd, unsigned thread, u32 children_mask) {
    DeskWindow *w = suspended + owner;
    if (w->id != hwnd || w->thread != guest_tid(guest_pid(owner), thread) ||
        frames->saved_views[owner] != (u64)children_mask << 1)
        return 5;
    if (desk[owner].id || frames->open_views[owner] || frames->views[owner][0].painting ||
        sent[owner].sender || sent[owner].issued)
        return 170;
    const OwnerSurface *s = backgrounds + owner;
    desk[owner] = *w;
    if (w->count)
        input_changes[owner] |= QsPosted;
    frames->modal[owner] = frames->saved_views[owner] = 0;
    frames->stride[owner] = s->stride;
    popup_boxes[owner] = s->box;
    popup_styles[owner] = s->style;
    popup_state[owner] = s->state;
    popup_disabled[owner] = 1;
    popup_shown[owner] = s->shown;
    presented[owner] = s->presented;
    close_dimmed[owner] = s->dimmed;
    titles[owner] = s->title;
    window_bars[owner] = s->bar;
    published_carets[owner] = s->caret;
    memcpy(plane_at(frames->painted, owner), s->pixels, s->stride * client_height(owner));
    memset(frames->touched[owner], 0, ScreenHeight);
    replace_region(&frames->views[owner][0].update, 0);
    frames->views[owner][0].update = saved_root[owner];
    saved_root[owner] = (Region){0};
    abandon_owner(owner);
    if (workspace && presented[owner] && popup_shown[owner])
        send_workspace();
    return 0;
}

// The controls are ordinary guest USER32 controls. The directory
// snapshot comes only from the session broker, just as for FindFirstFile.
static void picker_label(u64 hwnd, u32 id, const u16 *text) {
    GuestWindow *w = child_control(hwnd, id);
    if (!w || w->klass->kind != StaticClass)
        return;
    unsigned n = 0;
    while (n < 63 && text[n])
        n++;
    if (n && edit_lead(text[n - 1]))
        n--;
    memcpy(w->title, text, n * 2);
    w->title[n] = 0;
    change_control(w);
}
static int picker_match(const u16 *leaf) {
    const u16 *pattern = picker.masks[picker.index].ch;
    Name mask;
    while (*pattern) {
        unsigned n = 0;
        while (*pattern && *pattern != ';')
            mask.ch[n++] = *pattern++;
        mask.ch[n] = 0;
        if (n && disk_match(mask.ch, leaf))
            return 1;
        if (*pattern)
            pattern++;
    }
    return 0;
}
static int picker_listing(u64 hwnd, const Name *dir) {
    GuestWindow *w = child_control(hwnd, PickerList);
    if (!w || w->klass->kind != ListClass)
        return error(1400);
    Name mask = *dir;
    unsigned used = units(&mask);
    if (used + 2 >= NameUnits)
        return error(206);
    if (used)
        mask.ch[used++] = '\\';
    mask.ch[used++] = '*';
    mask.ch[used] = 0;
    Message m = {.op = ScanFolder};
    put_path(&m, &mask);
    if (!rpc(&m))
        return 0;
    if (m.n > sizeof m.data)
        fail("common dialog directory size", m.n);
    ListData *b = list_data(w);
    list_reset(b);
    for (unsigned offset = 0; offset < m.n;) {
        const u8 *row = m.data + offset;
        unsigned left = m.n - offset;
        if (left < DirectoryRow)
            fail("common dialog short entry", left);
        u32 size = decode(row + DiskStatBytes, 2);
        if (!size || (size & 1) || size >= 2 * NameUnits || size > left - DirectoryRow)
            fail("common dialog entry size", size);
        offset += DirectoryRow + size;
        Name item = {0};
        memcpy(item.ch, row + DirectoryRow, size);
        int folder = !!(decode(row, 4) & 16);
        if (item.ch[0] == '.' && (!item.ch[1] || (item.ch[1] == '.' && !item.ch[2] && !dir->ch[0])))
            continue;
        if (!folder && !picker_match(item.ch))
            continue;
        // Use a trailing separator to distinguish folders visually.
        u16 label[NameUnits + 1];
        unsigned n = size / 2;
        memcpy(label, item.ch, size);
        if (folder)
            label[n++] = '\\';
        label[n] = 0;
        int at = list_insert(b, list_sorted(b, label, n), label, n);
        if (at < 0)
            return error(8);
        b->items[at].data = folder;
    }
    picker.folder = *dir;
    picker.confirming = 0;
    list_change(w);
    u16 display[PathUnits];
    unsigned n = full_path(dir, 0, (u8 *)display);
    display[n] = 0;
    picker_label(hwnd, PickerLocation, display);
    picker_label(hwnd, PickerStatus, b->count ? u"" : u"ファイルがありません");
    return 1;
}
static void picker_change_folder(u64 hwnd, const Name *dir) {
    if (!picker_listing(hwnd, dir)) {
        picker_label(hwnd, PickerStatus, u"フォルダーを開けません");
        return;
    }
    GuestWindow *edit = child_control(hwnd, PickerEdit);
    if (!picker.save && edit && edit->klass->kind == EditClass)
        edit_replace(edit, ESet, 0, u"", 0);
}
static u32 picker_attributes(const Name *name) {
    Message m = {.op = AttributesDisk};
    put_path(&m, name);
    return rpc(&m);
}
static void picker_accept(u64 hwnd, const EditVersion *e) {
    ResolvedPath path;
    if (!e->length || e->length > 259 ||
        !resolve_from((const u8 *)e->value, 2 * e->length, 0, &picker.folder, &path)) {
        picker_label(hwnd, PickerStatus, u"ファイル名を確認してください");
        return;
    }
    Name target = path.relative;
    u32 attrs = picker_attributes(&target);
    if (attrs != 0xffffffffu && (attrs & 16)) {
        picker_change_folder(hwnd, &target);
        return;
    }
    if (path.trailing || !target.ch[0]) {
        picker_label(hwnd, PickerStatus, u"フォルダーを確認してください");
        return;
    }
    unsigned len = units(&target), ext = units(&picker.extension);
    for (unsigned i = leaf_index(&target); i < len; i++)
        if (target.ch[i] == '.')
            ext = 0;
    if (ext && (picker.save || attrs == 0xffffffffu)) {
        if (len + 1 + ext >= NameUnits) {
            picker_label(hwnd, PickerStatus, u"ファイル名が長すぎます");
            return;
        }
        target.ch[len++] = '.';
        memcpy(target.ch + len, picker.extension.ch, 2 * (ext + 1));
        attrs = picker_attributes(&target);
    }
    if (attrs == 0xffffffffu) {
        if (last_error != 2 || picker.flags & FileNeedFile) {
            picker_label(hwnd, PickerStatus, u"ファイルが見つかりません");
            return;
        }
        Name dir = parent_name(&target);
        u32 parent = picker_attributes(&dir);
        if (parent == 0xffffffffu || !(parent & 16)) {
            picker_label(hwnd, PickerStatus, u"フォルダーが見つかりません");
            return;
        }
    } else {
        if (attrs & 16) {
            picker_change_folder(hwnd, &target);
            return;
        }
        if ((attrs & 1) && (picker.flags & FileNoReadOnly)) {
            picker_label(hwnd, PickerStatus, u"読み取り専用です");
            return;
        }
        if (picker.save && (picker.flags & FileOverwrite) &&
            (!picker.confirming || !same_disk_name(&target, &picker.confirmed_path))) {
            picker.confirming = 1;
            picker.confirmed_path = target;
            picker_label(hwnd, PickerStatus, u"上書きするにはもう一度保存を押してください");
            return;
        }
    }
    end_dialog(hwnd, picker_choose(&target));
}
static int picker_selection(u64 hwnd, GuestWindow *list, GuestWindow *field, int accept) {
    ListData *b = list_data(list);
    int index = b->current;
    if (!list_index(b, index))
        return 0;
    ListItem *item = b->items + index;
    const u16 *text = list_text(b, index);
    if (item->length && text[item->length - 1] == '\\') {
        if (accept) {
            ResolvedPath path;
            if (resolve_from((const u8 *)text, 2 * item->length, 0, &picker.folder, &path))
                picker_change_folder(hwnd, &path.relative);
            else
                picker_label(hwnd, PickerStatus, u"フォルダーを確認してください");
        }
        return 1;
    }
    edit_replace(field, ESet, 0, text, item->length);
    return 0;
}
static void picker_command(u64 hwnd, u64 wp, u64 lp) {
    unsigned id = (u16)wp, code = (u16)(wp >> 16);
    if (id == 2 && !code) {
        threads[running].dialog_error = 0;
        end_dialog(hwnd, 0);
        return;
    }
    GuestWindow *edit = child_control(hwnd, PickerEdit);
    GuestWindow *list = child_control(hwnd, PickerList);
    GuestWindow *filter = child_control(hwnd, PickerFilter);
    if (!edit || !list || !filter || edit->klass->kind != EditClass ||
        list->klass->kind != ListClass || filter->klass->kind != ComboClass) {
        picker_error(DlgInitError, 1400);
        end_dialog(hwnd, 0);
        return;
    }
    if (id == PickerEdit && lp == edit->hwnd && code == EnChange) {
        picker.confirming = 0;
        picker_label(hwnd, PickerStatus, u"");
        if (window.focused == edit->hwnd)
            list_set_current(list, -1);
        return;
    }
    if (id == PickerFilter && lp == filter->hwnd && code == CbnChange) {
        int which = list_data(filter)->current;
        if ((unsigned)which < picker.count) {
            picker.index = which;
            if (!picker_listing(hwnd, &picker.folder))
                picker_label(hwnd, PickerStatus, u"一覧を更新できません");
        }
        return;
    }
    if (id == PickerList && lp == list->hwnd && (code == LbnChange || code == LbnDouble)) {
        if (picker_selection(hwnd, list, edit, code == LbnDouble) || code != LbnDouble)
            return;
    } else if (id == 1 && !code) {
        ListData *b = list_data(list);
        if (list_index(b, b->current)) {
            ListItem *entry = b->items + b->current;
            if (entry->length && list_text(b, b->current)[entry->length - 1] == '\\') {
                picker_selection(hwnd, list, edit, 1);
                return;
            }
        }
    } else
        return;
    if (modal_alive(hwnd) && edit->hwnd && !edit->destroying)
        picker_accept(hwnd, edit_version(edit_line(edit)));
}
static void picker_controls(DialogTemplate *t) {
    _Static_assert(ChildLimit >= 9, "file picker control count");
    t->root.style = 0x80c80000u | DsCenter | DsModalFrame;
    t->root.w = 236;
    t->root.h = 163;
    notice_label(t->root.title, picker.caption.ch[0] ? picker.caption.ch
                                : picker.save        ? u"名前を付けて保存"
                                                     : u"開く");
    DialogPart *p = notice_child(t, EditClass, PickerEdit, 70, 91, 158, 13);
    p->style |= EAutoH | TabStyle | GroupStyle;
    notice_label(p->title, picker.initial.ch);
    p = notice_child(t, ListClass, PickerList, 8, 21, 220, 64);
    p->style |= LNotify | LStrings | TabStyle;
    p = notice_child(t, ComboClass, PickerFilter, 70, 108, 158, 43);
    p->style |= ComboDropList | ComboStrings | TabStyle;
    p = notice_child(t, ButtonClass, 1, 103, 141, 60, 15);
    p->style |= TabStyle | BtnDefault;
    notice_label(p->title, picker.save ? u"保存" : u"開く");
    p = notice_child(t, ButtonClass, 2, 168, 141, 60, 15);
    p->style |= TabStyle | BtnPush;
    notice_label(p->title, u"キャンセル");
    p = notice_child(t, StaticClass, PickerLocation, 8, 7, 220, 11);
    p->style |= StaticNoPrefix;
    p = notice_child(t, StaticClass, PickerStatus, 8, 126, 220, 11);
    p->style |= StaticNoPrefix;
    p = notice_child(t, StaticClass, 0xffff, 8, 92, 54, 10);
    notice_label(p->title, u"ファイル名");
    p = notice_child(t, StaticClass, 0xffff, 8, 109, 60, 10);
    notice_label(p->title, u"ファイルの種類");
}
static int picker_start(u64 hwnd) {
    GuestWindow *field = child_control(hwnd, PickerEdit),
                *filter = child_control(hwnd, PickerFilter);
    if (!field || !filter)
        return error(1400);
    ListData *b = list_data(filter);
    for (unsigned i = 0; i < picker.count; i++)
        if (list_insert(b, -1, picker.labels[i].ch, units(picker.labels + i)) < 0)
            return error(8);
    list_set_current(filter, picker.index);
    if (!picker_listing(hwnd, &picker.folder))
        return 0;
    EditLine *e = edit_line(field);
    e->limit = 259;
    edit_selection(e, 0, edit_version(e)->length);
    dialog_state.modal = 1;
    dialog_state.command = picker_command;
    focus_item(hwnd, field->hwnd);
    return own_dialog(hwnd) && request_show(ShowNormal);
}
static u64 picker_dialog(unsigned id, u64 arg) {
    if (!picker_args(id, arg))
        return 0;
    DialogTemplate t = {0};
    picker_controls(&t);
    u64 owner = load(arg + 8, 8);
    if (!begin_owned(owner, 0))
        return picker_error(DlgInitError, last_error);
    queues[running].active = 1;
    u64 *sp = reg + (arm ? 31 : 4), top = *sp;
    if (top < STACK_AT(running) + 1024 || top > stack_top(running))
        fail("file dialog stack", top);
    u64 scratch = *sp = (top - 128) & ~15ul;
    u64 hwnd = build_dialog(&t, exe.va, scratch);
    u64 result = 0;
    if (hwnd && picker_start(hwnd)) {
        result = run_modal_dialog(hwnd, scratch);
        if (result == ~0ul)
            result = picker_error(0xffff, last_error);
    } else {
        u32 status = last_error;
        if (own_dialog(hwnd))
            window_api(ApiDestroyWindow, (u64[]){hwnd});
        picker_error(DlgInitError, status ? status : 50);
    }
    *sp = top;
    u32 extended = threads[running].dialog_error;
    finish_owned(owner);
    threads[running].dialog_error = extended;
    return result;
}

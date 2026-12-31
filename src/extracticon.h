// File-only shell extraction. Use the guest file broker and its ordinary
// sharing rules. No module is created and no code in an icon file runs.
static int standalone_icons(LinkInput *in, unsigned size, IconGroup *group) {
    u8 head[6], rows[16 * IconImages];
    if (size < 22 || !in->read(in->source, 0, head, 6) || decode(head, 4) != 0x10000)
        return 0;
    unsigned n = decode(head + 4, 2);
    if (!n || n > IconImages || n > (size - 6) / 16 || !in->read(in->source, 6, rows, 16 * n))
        return 0;
    // ICO offsets are file-relative and need not be DWORD-aligned.
    in->count = 1;
    in->section[0] = (LinkSection){.extent = size, .size = size};
    for (unsigned i = 0; i < n; ++i) {
        const u8 *row = rows + i * 16;
        unsigned bytes = decode(row + 8, 4), at = decode(row + 12, 4);
        if (at < 6 + 16 * n || at > size || bytes > size - at)
            return 0;
        for (unsigned j = 0; j < i; ++j) {
            const u8 *prior = rows + j * 16;
            unsigned other = decode(prior + 12, 4);
            if (other < at + bytes && at < other + decode(prior + 8, 4))
                return 0;
        }
        IconLeaf leaf = {.rva = at, .bytes = bytes};
        if (!icon_dib32(in, &leaf, row))
            return 0;
        group->images[i] = icon_bitmap(at, row);
    }
    group->id = 1;
    group->count = n;
    return 1;
}
static const IconBitmap *select_icon_image(const IconGroup *group, unsigned side) {
    const IconBitmap *chosen = 0;
    unsigned best = ~0u;
    for (unsigned i = 0; i < group->count; ++i) {
        const IconBitmap *b = group->images + i;
        unsigned weight;
        if (b->width <= side && b->height <= side)
            weight = 2 * side - b->width - b->height;
        else
            weight = 1024 + (b->width > side ? b->width - side : side - b->width) +
                     (b->height > side ? b->height - side : side - b->height);
        if (weight < best) {
            chosen = b;
            best = weight;
        }
    }
    return chosen;
}
static u32 extract_icon_bitmap(LinkInput *file, const IconGroup *group, unsigned side,
                               PrivateIcon **result) {
    const IconBitmap *source = select_icon_image(group, side);
    if (!source || !side || side > IconEdge)
        return 13;
    unsigned w = source->width, h = source->height;
    unsigned pitch = 4 * ((w + 31) / 32);
    u8 color[256 * 4], mask[32];
    if (!raster_cost(side * side))
        return 8;
    PrivateIcon *icon = allocate_icon(side, side, 32);
    if (!icon)
        return 8;
    *result = icon;
    unsigned previous = ~0u;
    for (unsigned y = 0; y < side; ++y) {
        unsigned row = h - 1 - y * h / side;
        if (row != previous) {
            u64 start = (u64)source->rva + 40;
            if (!link_fetch(file, start + 4 * row * w, color, 4 * w) ||
                !link_fetch(file, start + 4 * w * h + row * pitch, mask, pitch))
                return 13;
            previous = row;
        }
        for (unsigned x = 0; x < side; ++x) {
            unsigned col = x * w / side;
            icon_store(icon, y * side + x, mask[col / 8] & (0x80 >> (col % 8)),
                       decode(color + 4 * col, 4));
        }
    }
    return 0;
}
// Keep each private handle unpublished until both the extraction and
// file close have succeeded. The shell return count can differ from the
// number of handles written to the two arrays.
enum { ExtractSlots = 2 };
typedef struct {
    PrivateIcon *icons[2][ExtractSlots];
    unsigned count;
} IconBatch;
static u32 extract_icon_file(u64 handle, const u64 *a, IconBatch *batch) {
    Message m = {.op = SizeDisk, .value = handle};
    if (!rpc(&m))
        return last_error;
    if (m.b)
        return 50;
    FileLink view = {.handle = handle, .length = m.a, .scratch = &m};
    LinkInput input = {.source = &view, .read = file_link_read};
    IconGroup group;
    u8 prefix[2];
    if (!input.read(&view, 0, prefix, sizeof prefix))
        return view.status ? view.status : 13;
    int image = decode(prefix, 2) == 0x5a4d;
    if (!(image ? read_icon_resources(&input, view.length, &group)
                : standalone_icons(&input, view.length, &group)))
        return view.status ? view.status : 50;
    if (!a[2] && !a[3]) {
        batch->count = 1;
        return 0;
    }
    unsigned index = a[1], requested = a[4];
    if (!requested || (index && ((int)index > 0 || 0u - index != group.id)))
        return 0;
    // In the measured single-group PE, a two-slot request (including
    // by resource ID) fills both entries. Three or four slots give only
    // the first entry in each array. Never write beyond those entries.
    if (image && requested > 4)
        return 50;
    unsigned slots = image && requested == 2 ? 2 : 1;
    unsigned span = 8 * slots;
    u64 distance = a[2] < a[3] ? a[3] - a[2] : a[2] - a[3];
    if (a[2] && a[3] && distance < span)
        return 87;
    for (unsigned side = 0; side < 2; ++side)
        if (a[2 + side])
            access_at(a[2 + side], span, W);

    PrivateIcon *compact = 0;
    for (unsigned side = 0; side < 2; ++side) {
        if (!a[2 + side])
            continue;
        for (unsigned i = 0; i < slots; ++i) {
            PrivateIcon **dest = &batch->icons[side][i];
            // On the single-group PE, the extra slot has small metrics
            // even in the large-only array. Each icon is independently owned.
            int small = side || i;
            if (small && compact) {
                *dest = duplicate_icon(compact);
                if (!*dest)
                    return 8;
            } else {
                unsigned size = system_metric(small ? 49 : 11, LogicalDpi);
                u32 status = extract_icon_bitmap(&input, &group, size, dest);
                if (view.status || status)
                    return view.status ? view.status : status;
                if (small)
                    compact = *dest;
            }
        }
    }
    if (image && requested > 2)
        batch->count = 1;
    else
        batch->count = slots == 1 ? !!a[2] + !!a[3] : slots;
    return 0;
}
static u32 extract_error(u32 reason) {
    error(reason);
    return ~0u;
}
static u32 extract_icon_ex(const u64 *a, int wide) {
    if (!a[0] || (!a[2] && !a[3] && (int)a[1] != -1))
        return extract_error(87);
    ResolvedPath path;
    if (!resolve_path(a[0], wide, 0, &path))
        return ~0u;
    if (!path.relative.ch[0] || path.trailing)
        return extract_error(5);
    Message m = {.op = OpenDisk, .a = disk_access(0x80000000), .b = 1, .c = 3};
    put_path(&m, &path.relative);
    u64 handle = rpc(&m);
    if (handle == ~0ul)
        return ~0u;
    IconBatch batch = {0};
    u32 status = extract_icon_file(handle, a, &batch);
    m = (Message){.op = CloseObject, .value = handle};
    if (!rpc(&m) && !status)
        status = last_error;
    for (unsigned side = 0; side < 2; ++side)
        for (unsigned i = 0; i < ExtractSlots; ++i) {
            PrivateIcon *icon = batch.icons[side][i];
            if (!icon)
                continue;
            if (status)
                icon->id = 0;
            else
                save(a[2 + side] + 8 * i, 8, icon->id);
        }
    return status ? extract_error(status) : batch.count;
}

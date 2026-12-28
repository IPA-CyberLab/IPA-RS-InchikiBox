// Private, read-only linkage reports for an external Binary entry
// or an ordinary file in the caller's own volume. Each permits one
// bounded query. Never load an image or return the file contents.
#include "peinventory.h"
typedef struct {
    MsiExternalStream *stream;
    unsigned cached;
    u8 data[4096];
} LinkSource;
static int link_stream_index(MsiExternalStream *stream) {
    if (stream->size < 4096)
        return 1;
    CfbSweep *s = install_sweep;
    if (!cf_sweep_begin(s, &msi_external->cf, &stream->chain, stream->size, msi_package_fetch, 0) ||
        s->chain->length > sizeof(s->data) / 4)
        return 0;
    // Use the sweep buffer as a sector index instead of fetching payload
    // bytes from unrelated sections. The allocation claims are shared with
    // the ordinary catalog, including the cached prefix of this same stream.
    for (; s->sector < s->chain->length; s->sector++) {
        int known = s->sector < s->chain->used;
        u32 sector = known ? s->chain->ids[s->sector] : s->next;
        if (sector >= s->c->sectors || (!known && !cf_sweep_next(s, sector)))
            return 0;
        encode(s->data + s->sector * 4, 4, sector);
    }
    return s->next == CfbEnd;
}
static int link_stream_read(void *arg, unsigned offset, void *dest, unsigned n) {
    LinkSource *view = arg;
    const MsiExternalStream *stream = view->stream;
    if (offset > stream->size || n > stream->size - offset)
        return 0;
    if (stream->size < 4096) {
        memcpy(dest, stream->small + offset, n);
        return 1;
    }
    CfbSweep *s = install_sweep;
    unsigned bytes = s->c->sector;
    u8 *p = dest;
    while (n) {
        unsigned slot = offset / bytes, local = offset % bytes;
        if (slot >= s->chain->length)
            return 0;
        // Combine consecutive full sectors in an ordinary record read.
        // Neither the index nor a caller's untrusted length is a file offset.
        if (!local && n >= bytes) {
            u32 first = decode(s->data + slot * 4, 4);
            if (first >= s->c->sectors)
                return 0;
            unsigned span = 1;
            while (span < n / bytes && span < CfWindow / bytes && slot + span < s->chain->length &&
                   first + span < s->c->sectors &&
                   decode(s->data + (slot + span) * 4, 4) == first + span)
                span++;
            if (!cf_sweep_get(s, (first + 1) * bytes, p, span * bytes))
                return 0;
            p += span * bytes;
            offset += span * bytes;
            n -= span * bytes;
            continue;
        }
        if (view->cached != slot + 1) {
            u32 sector = decode(s->data + slot * 4, 4);
            if (sector >= s->c->sectors ||
                !cf_sweep_get(s, (sector + 1) * bytes, view->data, bytes))
                return 0;
            view->cached = slot + 1;
        }
        unsigned part = bytes - local;
        if (part > n)
            part = n;
        memcpy(p, view->data + local, part);
        p += part;
        offset += part;
        n -= part;
    }
    return 1;
}
// One inspection per --check-msi-media process. Bind the shared sector
// index either to a linkage query or to one verified Binary stream.
// Other media modes, mini-streams and arbitrary _Streams rows retain
// their original catalog budget. No additional broker authority.
static int checked_link;
static MsiExternalStream *checked_binary;
static u32 msi_record_piece(unsigned slot, unsigned start, u8 *dest, unsigned n) {
    if (!msi_external || slot >= MsiExternalStreams)
        return 6;
    MsiExternalStream *stream = msi_external->streams + slot;
    if (!check_media || !stream->binary || stream->size < 4096)
        return msi_stream_piece(msi_external, slot, start, dest, n);
    if (clients != 1 || borrowed_package || package_request || checked_link ||
        (checked_binary && checked_binary != stream))
        return 5;
    if (!install_sweep || !stream->units || stream->size > ImageLimit)
        return 50;
    if (stream->err)
        return stream->err;
    if (!checked_binary) {
        checked_binary = stream;
        if (!link_stream_index(stream))
            return stream->err = msi_media_error(&msi_external->cf);
    }
    if (install_sweep->chain != &stream->chain)
        return 5;
    LinkSource view = {.stream = stream};
    if (!link_stream_read(&view, start, dest, n))
        return stream->err = msi_media_error(&msi_external->cf);
    return 0;
}
static int link_number(const char *dll, unsigned number) {
    for (unsigned i = 1; i < SystemLimit; i++)
        if (sparse_exports(i) && same_ascii(module_names[i], dll))
            return numbered_service(i, number) != ApiCount;
    return 0;
}
static int link_declared(const char *dll, const char *name) {
    int owner = 0;
    for (unsigned i = 1; i < SystemLimit; i++)
        if (same_ascii(module_names[i], dll))
            owner = i;
    if (!owner)
        owner = contract_owner(dll);
    if (owner <= 0 || owner == NtKernel)
        return 0;
    if (owner == Ntdll && same_ascii(name, "__C_specific_handler"))
        return 1;
    for (unsigned i = 0; i < ApiCount; i++)
        if (module_exports(owner, i) && same_ascii(services[i].name, name))
            return 1;
    return 0;
}
static u32 link_report(u64 out, const LinkInventory *data, u32 capacity) {
    const u32 words[] = {data->machine,     data->length,      data->image,   data->sections,
                         data->descriptors, data->symbols,     data->missing, data->ordinal,
                         data->delay,       data->certificate, data->omitted, data->used};
    _Static_assert(sizeof words == LinkWords * 4, "link inventory wire header");
    // Preserve both existing formats. Only the exact longer size
    // requests the bounded control-metadata reads.
    int extended = capacity == LinkBytes + LinkLayoutWords * 4 || capacity == LinkPolicyBytes;
    u8 *p = access_at(out, extended ? capacity : sizeof words + data->used, W);
    if (extended)
        for (unsigned i = 0; i < LinkLayoutWords; i++)
            encode(p + LinkBytes + i * 4, 4, data->layout[i]);
    if (capacity == LinkPolicyBytes)
        for (unsigned i = 0; i < LinkPolicyWords; i++)
            encode(p + LinkBytes + (LinkLayoutWords + i) * 4, 4, data->policy[i]);
    for (unsigned i = 0; i < LinkWords; i++)
        encode(p + 4 * i, 4, words[i]);
    memcpy(p + sizeof words, data->names, data->used);
    return 0;
}
static u32 msi_link_inventory(u32 database, u64 name, u64 out, u32 capacity) {
    if (!check_media || clients != 1 || !msi_external || borrowed_package || package_request)
        return 5;
    MsiObject *db = msi_lookup(database);
    if (!db || db->kind != MsiDatabase || db->count != MsiBooks)
        return 6;
    if (!install_sweep)
        return 8;
    if (!name || !out)
        return 87;
    if (capacity < LinkBytes)
        return 122;
    if (checked_link || checked_binary)
        return 5;
    unsigned n;
    u32 status = msi_read_text(name, 1, &n);
    if (status)
        return status;
    if (!n || n >= NameUnits)
        return 87;
    u16 copy[NameUnits];
    memcpy(copy, msi.scratch, 2 * n);
    unsigned source, length;
    status = msi_binary_source(msi_books + MsiBooks, (MsiText){copy, n}, &source, &length);
    if (status)
        return status;
    if (source <= MsiLocalStreams || source > MsiLocalStreams + MsiExternalStreams || !length ||
        length > ImageLimit)
        return 50;
    LinkSource view = {.stream = msi_external->streams + (source - MsiLocalStreams - 1)};
    if (view.stream->err || view.stream->size != length)
        return MsiInvalid;
    checked_link = 1;
    if (!link_stream_index(view.stream))
        return msi_media_error(&msi_external->cf);
    LinkInput input = {.source = &view,
                       .policy = capacity == LinkPolicyBytes,
                       .read = link_stream_read,
                       .known = link_declared,
                       .known_number = link_number};
    LinkInventory data;
    if (!link_inventory(&input, length, &data))
        return msi_external->cf.io ? msi_media_error(&msi_external->cf) : 193;
    return link_report(out, &data, capacity);
}

#include "filelink.h"
static u32 file_link_inventory(u64 handle, u64 out, u32 capacity) {
    static int requested;
    if (clients != 1 || media_path || requested)
        return 5;
    if (!out)
        return 87;
    if (capacity < LinkBytes)
        return 122;
    Message size = {.op = SizeDisk, .value = handle};
    if (!rpc(&size))
        return last_error;
    if (size.b || size.a > MediaMax)
        return 50;
    requested = 1;
    FileLink view = {.handle = handle, .length = size.a};
    LinkInput input = {.source = &view,
                       .policy = capacity == LinkPolicyBytes,
                       .read = file_link_read,
                       .known = link_declared,
                       .known_number = link_number};
    LinkInventory data;
    if (!link_inventory(&input, view.length, &data))
        return view.status ? view.status : 193;
    return link_report(out, &data, capacity);
}

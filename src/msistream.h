// Binary record fields have an independent byte cursor. A local source is
// a snapshot. A mounted stream is held by the worker's immutable catalog.
static u32 msi_attach_stream(MsiObject *o, unsigned field, unsigned source, unsigned size) {
    u32 status = msi_put(o, field, 0, 0, 0);
    if (status)
        return status;
    MsiCell *p = msi_cell(o->token, field);
    p->stream = source;
    p->size = size;
    p->integer = MsiNull;
    return 0;
}
static u32 msi_snapshot(MsiObject *o, unsigned field, const u8 *p, unsigned n) {
    if (n > MsiStreamBytes)
        return 50;
    MsiCell *old = msi_cell(o->token, field);
    unsigned slot = 0;
    while (slot < MsiLocalStreams && msi.in_use[slot] && (!old || old->stream != slot + 1))
        slot++;
    if (slot == MsiLocalStreams)
        return 8;
    u32 status = msi_attach_stream(o, field, slot + 1, n);
    if (status)
        return status;
    msi.in_use[slot] = 1;
    memcpy(msi.files[slot], p, n);
    return 0;
}
static u32 msi_set_stream(MsiObject *o, unsigned field, MsiCell *p, u64 path, int wide) {
    if (!field || field > o->count)
        return 87;
    if (!path) {
        if (!p)
            return 13;
        if (!p->stream)
            return 1804;
        p->position = 0;
        return 0;
    }
    ResolvedPath name;
    if (!resolve_path(path, wide, 0, &name) || !name.relative.ch[0] || name.trailing)
        return 1619;
    u8 bytes[MsiStreamBytes];
    unsigned n;
    u32 status = msi_read_file(&name.relative, bytes, sizeof(bytes), &n);
    return status ? status : msi_snapshot(o, field, bytes, n);
}
// A stream number can outlive both the statement and the database handle.
// Installer calls run synchronously in one worker. Reuse only an entry
// that no outstanding record or executable _Streams view can still read.
static int msi_stream_busy(unsigned index) {
    unsigned source = index + MsiLocalStreams + 1;
    for (unsigned i = 0; i < MsiCells; i++)
        if (msi.cells[i].stream == source)
            return 1;
    for (unsigned i = 0; i < MsiHandles; i++) {
        MsiSelect *v = msi_views + i;
        if (msi.handles[i].kind == MsiView && v->active && v->binary && v->stream == source &&
            !v->cursor && v->db == msi_books + MsiBooks)
            return 1;
    }
    return 0;
}
static u32 msi_stream_source(MsiCatalog *s, const u16 *name, unsigned units, unsigned *source,
                             unsigned *size) {
    MsiExternalStream *stream = 0, *cached = 0;
    unsigned busy = 0;
    for (unsigned i = 0; i < MsiExternalStreams; i++) {
        MsiExternalStream *candidate = s->streams + i;
        if (!candidate->units) {
            stream = candidate;
            break;
        }
        int live = msi_stream_busy(i);
        busy += live;
        if (msi_same((MsiText){candidate->name, candidate->units}, (MsiText){name, units})) {
            if (candidate->err)
                return candidate->err;
            if (live) {
                *source = MsiLocalStreams + i + 1;
                *size = candidate->size;
                return 0;
            }
            cached = candidate;
        }
        // A size-only query for a large stream reserves no FAT sectors.
        // Never discard a chain that already owns sectors in cf.taken or
        // cf.minis. Doing so would turn a second open into an alias error.
        if (!live && !candidate->err && candidate->size >= 4096 && !candidate->chain.used)
            stream = candidate;
    }
    if (cached) {
        if (busy >= MsiOpenStreams)
            return 8;
        *source = MsiLocalStreams + (cached - s->streams) + 1;
        *size = cached->size;
        return 0;
    }
    u8 entry[128];
    s->cf.missing = 0;
    if (!cf_entry(&s->cf, name, units, entry))
        return s->cf.missing ? 0 : msi_media_error(&s->cf);
    if (!stream || busy >= MsiOpenStreams)
        return 8;
    u64 bytes = decode(entry + 120, 8);
    if (bytes > s->cf.size)
        return MsiInvalid;
    if (stream->units)
        memset(stream, 0, sizeof(*stream));
    stream->units = units;
    memcpy(stream->name, name, units * 2);
    stream->size = bytes;
    if (bytes < 4096) {
        unsigned n;
        if (!cf_read(&s->cf, name, units, stream->small, sizeof(stream->small), &n) || n != bytes)
            return stream->err = msi_media_error(&s->cf);
    } else {
        stream->chain.next = decode(entry + 116, 4);
        stream->chain.length = (bytes + s->cf.sector - 1) / s->cf.sector;
        if (stream->chain.next >= s->cf.sectors || stream->chain.length > s->cf.sectors)
            return stream->err = MsiInvalid;
    }
    *source = MsiLocalStreams + (stream - s->streams) + 1;
    *size = bytes;
    return 0;
}
static u32 msi_stream_piece(MsiCatalog *s, unsigned slot, unsigned start, u8 *dest, unsigned n) {
    if (!s || slot >= MsiExternalStreams)
        return 6;
    MsiExternalStream *stream = s->streams + slot;
    if (!stream->units || start > stream->size || n > stream->size - start)
        return 87;
    if (stream->err)
        return stream->err;
    if (stream->size < 4096) {
        memcpy(dest, stream->small + start, n);
        return 0;
    }
    while (n) {
        unsigned part = s->cf.sector - start % s->cf.sector;
        if (part > n)
            part = n;
        if (!cf_chain(&s->cf, &stream->chain, start, dest, part))
            return stream->err = msi_media_error(&s->cf);
        start += part;
        dest += part;
        n -= part;
    }
    return 0;
}
static u32 msi_record_piece(unsigned slot, unsigned start, u8 *dest, unsigned n);
static u32 msi_read_stream(MsiObject *o, unsigned field, MsiCell *p, u64 out, u64 count) {
    if (!count || !field)
        return 87;
    // A missing field clears the count. A present, non-stream
    // field reports ERROR_INVALID_DATATYPE and preserves it.
    if (field > o->count || !p) {
        save(count, 4, 0);
        return 13;
    }
    if (!p->stream)
        return 1804;
    unsigned remaining = p->size - p->position;
    unsigned n = load(count, 4);
    access_at(count, 4, W);
    if (!out) {
        save(count, 4, remaining);
        return 0;
    }
    if (n > remaining)
        n = remaining;
    if (n > CfbBytes)
        return 50;
    if (n) {
        u8 *target = access_at(out, n, W);
        if (p->stream <= MsiLocalStreams)
            memcpy(target, msi.files[p->stream - 1] + p->position, n);
        else {
            // The file staging area is only used while opening the catalog.
            // Do not expose any partial transfer to the PE on an error.
            u8 *stage = msi_books[MsiBooks].file;
            u32 err = msi_record_piece(p->stream - MsiLocalStreams - 1, p->position, stage, n);
            if (err)
                return err;
            memcpy(target, stage, n);
        }
        p->position += n;
    }
    save(count, 4, n);
    return 0;
}
// _Streams is a virtual table. Bind a single exact Name, never a host
// path. The literal/parameter text is copied out of the caller's record.
static int msi_stream_key(MsiSelect *v, MsiText name) {
    if (!name.n || name.n > 62)
        return 0;
    for (unsigned i = 0; i < name.n; i++)
        if (name.s[i] < 32)
            return 0;
    memcpy(v->stream_name, name.s, 2 * name.n);
    v->name_length = name.n;
    return 1;
}
static int msi_select_stream(MsiSelect *v, MsiData *db, MsiText text) {
    MsiSql q = {text.s, text.n, 0};
    *v = (MsiSelect){.db = db, .binary = 1};
    if (!sql_keyword(&q, "SELECT"))
        return 0;
    if (sql_char(&q, '*')) {
        v->columns[1] = 1;
        v->count = 2;
    } else
        do {
            MsiText column = sql_identifier(&q);
            unsigned data = msi_same(column, MSI_LITERAL("Data"));
            if ((!data && !msi_same(column, MSI_LITERAL("Name"))) || v->count >= 2 ||
                (v->count && v->columns[0] == data))
                return 0;
            v->columns[v->count++] = data;
        } while (sql_char(&q, ','));
    if (!sql_keyword(&q, "FROM") || !msi_same(sql_identifier(&q), MSI_LITERAL("_Streams")) ||
        !sql_keyword(&q, "WHERE") || !msi_same(sql_identifier(&q), MSI_LITERAL("Name")) ||
        !sql_char(&q, '='))
        return 0;
    if (sql_char(&q, '?'))
        v->mode = MsiMarker;
    else if (!sql_char(&q, '\'') || !msi_stream_key(v, sql_delimited(&q, '\'')))
        return 0;
    sql_space(&q);
    return q.pos == q.n;
}
static u32 msi_execute_stream(MsiSelect *v, MsiObject *parameter) {
    v->active = v->cursor = v->stream = v->stream_size = 0;
    if (v->mode == MsiMarker) {
        MsiCell *p = parameter ? msi_cell(parameter->token, 1) : 0;
        if (!p || !p->length || !msi_stream_key(v, (MsiText){msi.pool + p->offset, p->length}))
            return 1627;
    }
    u16 coded[31];
    unsigned n = msi_encoded((MsiText){v->stream_name, v->name_length}, coded, 0);
    if (!n)
        return 87;
    if (msi_external && v->db == msi_books + MsiBooks) {
        u32 err = msi_stream_source(msi_external, coded, n, &v->stream, &v->stream_size);
        if (err)
            return err;
    } else {
        Cfb *book = &v->db->book;
        for (unsigned i = 0; i < book->count; i++) {
            const CfbStream *item = book->stream + i;
            if (decode(item->name + 64, 2) != 2 * n + 2)
                continue;
            unsigned j = 0;
            while (j < n && decode(item->name + 2 * j, 2) == coded[j])
                j++;
            if (j == n) {
                v->stream = i + 1;
                v->stream_size = item->size;
                break;
            }
        }
    }
    v->active = 1;
    return 0;
}
static u32 msi_stream_row(MsiSelect *v, int fetch, int types, u64 out) {
    if (fetch) {
        if (!v->active)
            return 1627;
        if (!v->stream || v->cursor) {
            save(out, 4, 0);
            return 259;
        }
    }
    MsiObject *row = msi_create(MsiRecord, v->count);
    if (!row)
        return 8;
    unsigned status = 0;
    for (unsigned i = 0; i < v->count && !status; i++) {
        unsigned data = v->columns[i];
        if (!fetch) {
            MsiText value = data ? MSI_LITERAL("Data") : MSI_LITERAL("Name");
            if (types)
                value = data ? MSI_LITERAL("V0") : MSI_LITERAL("s62");
            status = msi_put_text(row, i + 1, value);
        } else if (!data)
            status = msi_put_text(row, i + 1, (MsiText){v->stream_name, v->name_length});
        else if (msi_external && v->db == msi_books + MsiBooks)
            status = msi_attach_stream(row, i + 1, v->stream, v->stream_size);
        else {
            const Cfb *book = &v->db->book;
            const CfbStream *item = book->stream + v->stream - 1;
            status = msi_snapshot(row, i + 1, book->data + item->offset, item->size);
        }
    }
    if (fetch && !status)
        v->cursor = 1;
    return msi_record_result(row, status, out);
}

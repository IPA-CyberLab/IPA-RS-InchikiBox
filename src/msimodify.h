// Read-only operations on simple, non-binary projections. Refresh and
// seek replace the caller's record, never a database page or the cursor.
typedef struct {
    u32 view, record, row;
} RecordSource;
static RecordSource record_sources[MsiHandles];
static void view_reset(MsiSelect *v, u32 view) {
    memset(v->errors, 0, sizeof v->errors);
    for (unsigned i = 0; i < MsiHandles; i++)
        if (record_sources[i].view == view)
            record_sources[i] = (RecordSource){0};
}
static void view_remember(u32 view, MsiObject *row, unsigned source) {
    record_sources[row - msi.handles] = (RecordSource){view, row->token, source};
}
// A composite key needs every key component exactly once. Values come
// from the supplied record in projection order, not physical column order.
static int view_key_layout(const MsiSelect *v, unsigned *first) {
    unsigned projected = 0, keys = 0;
    for (unsigned j = 0; j < v->table->count; j++) {
        if (v->table->columns[j].type & MsiKey)
            keys |= 1u << j;
    }
    *first = v->count;
    for (unsigned i = 0; i < v->count; i++) {
        unsigned bit = 1u << v->columns[i];
        if (projected & bit)
            return 0;
        projected |= bit;
        if ((keys & bit) && *first == v->count)
            *first = i;
    }
    return keys && (projected & keys) == keys;
}
static unsigned view_seek_row(MsiSelect *v, const MsiObject *row, int filtered) {
    u32 key[MsiColumns];
    for (unsigned i = 0; i < v->count; i++) {
        const MsiColumn *c = v->table->columns + v->columns[i];
        if (!(c->type & MsiKey))
            continue;
        MsiCell *p = msi_cell(row->token, i + 1);
        if (!p || p->stream)
            return v->table->rows;
        if (c->type & MsiStringType) {
            if (!p->length)
                return v->table->rows;
            key[i] = sql_find_value(v->db, (MsiText){msi.pool + p->offset, p->length});
        } else {
            key[i] = msi_integer(p);
            if (key[i] == MsiNull)
                return v->table->rows;
        }
    }
    for (unsigned r = 0; r < v->table->rows; r++) {
        if (filtered && !sql_matches(v, r))
            continue;
        int equal = 1;
        for (unsigned i = 0; i < v->count; i++) {
            unsigned k = v->columns[i];
            const MsiColumn *c = v->table->columns + k;
            if (!(c->type & MsiKey))
                continue;
            u32 raw = msi_raw(v->table, r, k);
            u32 value = c->type & MsiStringType ? raw : msi_number(raw, c->width);
            if (key[i] != value) {
                equal = 0;
                break;
            }
        }
        if (equal)
            return r;
    }
    return v->table->rows;
}
static u32 view_refresh(MsiSelect *v, MsiObject *row, unsigned source) {
    unsigned cells = 0, characters = msi.used;
    for (unsigned i = 0; i < MsiCells; i++) {
        const MsiCell *p = msi.cells + i;
        if (p->record == row->token && p->field)
            characters -= p->length;
        else if (p->record)
            cells++;
    }
    for (unsigned i = 0; i < v->count; i++) {
        unsigned k = v->columns[i], raw = msi_raw(v->table, source, k);
        if (raw) {
            cells++;
            if (v->table->columns[k].type & MsiStringType)
                characters += v->db->strings[raw].n;
        }
    }
    if (cells > MsiCells || characters > MsiChars)
        return 8;
    // Capacity for every new field has been checked before altering one.
    for (unsigned i = 0; i < MsiCells; i++) {
        MsiCell *p = msi.cells + i;
        if (p->record == row->token && p->field)
            msi_remove(p);
    }
    return sql_row(v, row, source);
}
enum {
    ViewDuplicate = 1,
    ViewRequired = 2,
    ViewOverflow = 4,
    ViewUnderflow = 5,
    ViewStringOverflow = 28
};
static u32 view_validate(MsiSelect *v, MsiObject *row, int mode) {
    // No silent omission of constraints from _Validation or missing columns.
    unsigned first;
    if (v->count != v->table->count || !view_key_layout(v, &first) ||
        msi_table(v->db, MSI_LITERAL("_Validation")))
        return 50;
    u8 pending[MsiColumns] = {0};
    for (unsigned i = 0; i < v->count; i++) {
        MsiCell *p = msi_cell(row->token, i + 1);
        unsigned type = v->table->columns[v->columns[i]].type;
        if (!p) {
            if (!(type & MsiOptional))
                pending[i] = ViewRequired;
        } else if (p->stream)
            return 50;
        else if (type & MsiStringType) {
            if (!p->length)
                return 50;
            if ((type & 255) && p->length > (type & 255))
                pending[i] = ViewStringOverflow;
        } else {
            int n = msi_integer(p);
            if ((u32)n == MsiNull)
                return 50;
            if ((type & 255) == 2) {
                if (n > 32767)
                    pending[i] = ViewOverflow;
                else if (n < -32767)
                    pending[i] = ViewUnderflow;
            }
        }
    }
    if (mode == 9 && view_seek_row(v, row, 0) < v->table->rows)
        pending[first] = ViewDuplicate;
    memcpy(v->errors, pending, sizeof pending);
    for (unsigned i = 0; i < v->count; i++)
        if (pending[i])
            return 13;
    return 0;
}
static u32 view_modify(MsiSelect *v, u32 view, int mode, u32 record) {
    MsiObject *row = msi_lookup(record);
    if (!row || row->kind != MsiRecord)
        return 6;
    if (mode < -1 || mode > 11)
        return 87;
    if (!v->active || row->count != v->count)
        return 1627;
    memset(v->errors, 0, sizeof v->errors);
    if (v->binary || !v->table)
        return 50;
    for (unsigned i = 0; i < v->count; i++)
        if (msi_object_type(v->table->columns[v->columns[i]].type))
            return 50;
    if (mode == -1) {
        unsigned first;
        if (!view_key_layout(v, &first))
            return 50;
        unsigned r = view_seek_row(v, row, 1);
        if (r == v->table->rows)
            return 1627;
        u32 status = view_refresh(v, row, r);
        if (!status)
            view_remember(view, row, r);
        return status;
    }
    if (mode == 9)
        return view_validate(v, row, mode);
    if (mode != 0 && mode != 8)
        return 50;
    RecordSource origin = record_sources[row - msi.handles];
    if (origin.view != view || origin.record != record || origin.row >= v->table->rows ||
        !sql_matches(v, origin.row))
        return 1627;
    if (mode == 8)
        return view_validate(v, row, mode);
    return view_refresh(v, row, origin.row);
}
static u32 view_get_error(MsiSelect *v, u64 column, u64 length) {
    if (!length || !column)
        return (u32)-3;
    for (unsigned i = 0; i < v->count; i++) {
        if (!v->errors[i])
            continue;
        MsiText name = v->table->columns[v->columns[i]].name;
        u32 code = v->errors[i];
        u32 status = msi_copy_text(name.s, name.n, 1, column, length);
        if (status)
            return status == 234 ? (u32)-2 : (u32)-1;
        v->errors[i] = 0;
        return code;
    }
    return msi_copy_text(u"", 0, 1, column, length) ? (u32)-1 : 0;
}

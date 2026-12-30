// Read-only operations on simple, non-binary projections. Refresh and
// seek replace the caller's record without touching a database page.
typedef struct {
    u32 view, record, row;
} RecordSource;
static RecordSource record_sources[MsiHandles];
static void view_reset(MsiSelect *v, u32 view) {
    v->next_error = 0;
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
typedef struct {
    unsigned required;
    int low, high;
} ValidationRule;
// Handle a complete, simple _Validation table. Any category, set or
// foreign link on a participating column needs additional validation.
// Do not claim success for only the constraints we happen to recognize.
static u32 validation_rules(MsiSelect *v, const MsiTable *rules, ValidationRule *out) {
    const MsiText fields[] = {MSI_LITERAL("Table"),     MSI_LITERAL("Column"),
                              MSI_LITERAL("Nullable"),  MSI_LITERAL("MinValue"),
                              MSI_LITERAL("MaxValue"),  MSI_LITERAL("KeyTable"),
                              MSI_LITERAL("KeyColumn"), MSI_LITERAL("Category"),
                              MSI_LITERAL("Set"),       MSI_LITERAL("Description")};
    if (!rules->data || rules->count != 10)
        return 50;
    for (unsigned i = 0; i < 10; i++) {
        const MsiColumn *c = rules->columns + i;
        int numeric = i == 3 || i == 4 || i == 6;
        if (!msi_same(c->name, fields[i]) || !!(c->type & MsiStringType) == numeric ||
            !!(c->type & MsiKey) != (i < 2) || (numeric && c->width != (i == 6 ? 2u : 4u)))
            return 50;
    }
    MsiData *db = v->db;
    u32 present = 0;
    for (unsigned row = 0; row < rules->rows; row++) {
        if (!msi_same(db->strings[msi_raw(rules, row, 0)], v->table->name))
            continue;
        int col = msi_column(v->table, db->strings[msi_raw(rules, row, 1)]);
        if (col < 0 || (present & (1u << col)))
            return 50;
        present |= 1u << col;
        for (unsigned i = 5; i <= 8; i++)
            if (msi_raw(rules, row, i))
                return 50;
        MsiText nullable = db->strings[msi_raw(rules, row, 2)];
        if (!msi_same(nullable, MSI_LITERAL("Y")) && !msi_same(nullable, MSI_LITERAL("N")))
            return 50;
        unsigned min = msi_raw(rules, row, 3), max = msi_raw(rules, row, 4);
        if ((min || max) && (v->table->columns[col].type & MsiStringType))
            return 50;
        ValidationRule *rule = out + col;
        rule->required = nullable.s[0] == 'N';
        rule->low = min ? (int)msi_number(min, 4) : -2147483647;
        rule->high = max ? (int)msi_number(max, 4) : 2147483647;
        if (rule->low > rule->high)
            return 50;
    }
    return present == (~0u >> (32 - v->count)) ? 0 : 50;
}
static u32 view_validate(MsiSelect *v, MsiObject *row, int mode) {
    // No silent omission of constraints from _Validation or missing columns.
    unsigned first;
    if (!v->count || v->count != v->table->count || !view_key_layout(v, &first))
        return 50;
    ValidationRule constraints[MsiColumns] = {0};
    const MsiTable *rules = msi_table(v->db, MSI_LITERAL("_Validation"));
    if (rules && validation_rules(v, rules, constraints))
        return 50;
    u8 pending[MsiColumns] = {0};
    for (unsigned i = 0; i < v->count; i++) {
        MsiCell *p = msi_cell(row->token, i + 1);
        unsigned type = v->table->columns[v->columns[i]].type;
        const ValidationRule *rule = constraints + v->columns[i];
        if (!p) {
            // VALIDATE_NEW needs a representable key before the rule
            // checks. Conversion failures leave no column diagnostics.
            if (mode == 9 && rules && (type & MsiKey) && !(type & MsiOptional))
                return 1627;
            if (!(type & MsiOptional) || rule->required)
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
            if (rules && n > rule->high)
                pending[i] = ViewOverflow;
            else if (rules && n < rule->low)
                pending[i] = ViewUnderflow;
            if ((type & 255) == 2) {
                if (mode == 9 && rules && (n > 32767 || n < -32767))
                    return 1627;
                if (n > 32767)
                    pending[i] = ViewOverflow;
                else if (n < -32767)
                    pending[i] = ViewUnderflow;
            }
        }
    }
    if (mode == 9 && view_seek_row(v, row, 0) < v->table->rows)
        pending[first] = ViewDuplicate;
    v->next_error = 0;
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
    v->next_error = 0;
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
        if (r == v->table->rows) {
            // In the measured Windows engine the record is cleared and
            // fetching restarts at the first eligible row on a miss.
            v->cursor = 0;
            msi_clear(row);
            record_sources[row - msi.handles] = (RecordSource){0};
            return 1627;
        }
        u32 status = view_refresh(v, row, r);
        if (!status) {
            v->cursor = r + 1;
            view_remember(view, row, r);
        }
        return status;
    }
    if (mode == 9)
        v->cursor = 0;
    if (mode == 9 || mode == 8) {
        RecordSource source = record_sources[row - msi.handles];
        if (mode == 8 && (source.view != view || source.record != record ||
                          source.row >= v->table->rows || !sql_matches(v, source.row)))
            return 1627;
        // The column schema alone cannot authorize VALIDATE[_NEW].
        // A database without validation metadata fails the operation.
        if (!msi_table(v->db, MSI_LITERAL("_Validation")))
            return 1627;
        return view_validate(v, row, mode);
    }
    if (mode != 0)
        return 50;
    RecordSource origin = record_sources[row - msi.handles];
    if (origin.view != view || origin.record != record || origin.row >= v->table->rows ||
        !sql_matches(v, origin.row))
        return 1627;
    u32 status = view_refresh(v, row, origin.row);
    if (!status)
        v->cursor = origin.row + 1;
    return status;
}
static u32 view_get_error(MsiSelect *v, u64 column, u64 length, int wide) {
    if (!length || !column)
        return (u32)-3;
    // A and W walk the same list. Even a truncated column advances
    // the cursor. The empty result ends a pass and rewinds the list.
    for (unsigned i = v->next_error; i < v->count; i++) {
        if (!v->errors[i])
            continue;
        MsiText name = v->table->columns[v->columns[i]].name;
        u32 code = v->errors[i];
        u32 status = msi_copy_text(name.s, name.n, wide, column, length);
        if (status && status != 234)
            return (u32)-1;
        v->next_error = i + 1;
        return status ? (u32)-2 : code;
    }
    v->next_error = 0;
    return msi_copy_text(u"", 0, wide, column, length) ? (u32)-1 : 0;
}

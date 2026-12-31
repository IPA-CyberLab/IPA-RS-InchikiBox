// A small read-only subset of Windows Installer SQL. Neither SQL text nor
// arguments are dispatched to a shell, external engine or host path API.
enum { MsiAll, MsiLiteral, MsiMarker };
typedef struct {
    MsiData *db;
    MsiTable *table;
    unsigned count, columns[MsiColumns];
    unsigned mode, filter, literal, bound, cursor, active;
    unsigned binary, name_length, stream, stream_size;
    u16 stream_name[62];
    unsigned next_error;
    u8 errors[MsiColumns];
} MsiSelect;
typedef struct {
    const u16 *s;
    unsigned n, pos;
} MsiSql;
static u16 sql_peek(const MsiSql *q) {
    return q->pos < q->n ? q->s[q->pos] : 0;
}
static void sql_space(MsiSql *q) {
    for (;;) {
        unsigned ch = sql_peek(q);
        if (ch != ' ' && ch != '\r' && ch != '\n' && ch != '\t')
            return;
        q->pos++;
    }
}
static int sql_char(MsiSql *q, u16 c) {
    sql_space(q);
    if (sql_peek(q) != c)
        return 0;
    q->pos++;
    return 1;
}
static int sql_identifier_char(u16 ch) {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_' ||
           (ch >= '0' && ch <= '9') || ch >= 0x80;
}
static int sql_keyword(MsiSql *q, const char *token) {
    sql_space(q);
    while (*token) {
        u16 c = sql_peek(q);
        if (c >= 'a' && c <= 'z')
            c -= 32;
        if (c != (unsigned)*token++)
            return 0;
        q->pos++;
    }
    return !sql_identifier_char(sql_peek(q));
}
static MsiText sql_delimited(MsiSql *q, u16 ch) {
    unsigned start = q->pos;
    while (q->pos < q->n && sql_peek(q) != ch)
        q->pos++;
    if (q->pos == q->n)
        return (MsiText){0};
    MsiText result = {q->s + start, q->pos - start};
    q->pos++;
    return result;
}
static MsiText sql_identifier(MsiSql *q) {
    if (sql_char(q, '`'))
        return sql_delimited(q, '`');
    unsigned start = q->pos;
    while (sql_identifier_char(sql_peek(q)))
        q->pos++;
    return (MsiText){q->s + start, q->pos - start};
}
static u32 sql_find_value(const MsiData *db, MsiText text) {
    for (unsigned i = 1; i < db->ids; i++)
        if (text.n && msi_same(db->strings[i], text))
            return i;
    return ~0u;
}
typedef struct {
    unsigned code;
    MsiText name;
} MsiSqlError;
static int sql_diagnose(MsiSqlError *problem, unsigned code, MsiText name) {
    if (problem)
        *problem = (MsiSqlError){code, name};
    return 0;
}
static int sql_prepare(MsiSelect *view, MsiData *db, MsiText text, MsiSqlError *problem) {
    MsiSql q = {text.s, text.n, 0};
    MsiText names[MsiColumns];
    *view = (MsiSelect){.db = db};
    if (!sql_keyword(&q, "SELECT"))
        return 0;
    int star = sql_char(&q, '*');
    if (!star) {
        do {
            MsiText name = sql_identifier(&q);
            if (!name.n && !view->count && q.pos == q.n)
                return sql_diagnose(problem, 2238, (MsiText){0});
            if (!name.n || view->count == MsiColumns)
                return 0;
            names[view->count++] = name;
        } while (sql_char(&q, ','));
    }
    if (!sql_keyword(&q, "FROM"))
        return sql_diagnose(problem, 2238, (MsiText){0});
    MsiText name = sql_identifier(&q);
    MsiTable *t = msi_query_table(db, name);
    if (!t)
        return name.n ? sql_diagnose(problem, 2228, name) : 0;
    view->table = t;
    if (star)
        view->count = t->count;
    for (unsigned i = 0; i < view->count; i++) {
        int k = star ? (int)i : msi_column(t, names[i]);
        if (k < 0)
            return sql_diagnose(problem, 2235, names[i]);
        view->columns[i] = k;
    }
    sql_space(&q);
    if (q.pos == q.n)
        return 1;
    if (!sql_keyword(&q, "WHERE"))
        return 0;
    int k = msi_column(t, sql_identifier(&q));
    if (k < 0 || msi_object_type(t->columns[k].type) || !sql_char(&q, '='))
        return 0;
    view->filter = k;
    view->mode = MsiLiteral;
    if (sql_char(&q, '?'))
        view->mode = MsiMarker;
    else if (t->columns[k].type & MsiStringType) {
        if (!sql_char(&q, '\''))
            return 0;
        MsiText value = sql_delimited(&q, '\'');
        if (!value.s)
            return 0;
        view->literal = sql_find_value(db, value);
    } else {
        unsigned neg = sql_char(&q, '-'), n = 0, start = q.pos;
        while (sql_peek(&q) >= '0' && sql_peek(&q) <= '9') {
            unsigned d = sql_peek(&q) - '0';
            if (n > (0x7fffffffu - d) / 10)
                return 0;
            n = 10 * n + d;
            q.pos++;
        }
        if (start == q.pos)
            return 0;
        view->literal = neg ? 0u - n : n;
    }
    sql_space(&q);
    return q.pos == q.n;
}
static int sql_parse(MsiSelect *view, MsiData *db, MsiText text) {
    return sql_prepare(view, db, text, 0);
}
static u32 sql_execute(MsiSelect *v, MsiObject *params) {
    u32 value = v->literal;
    if (v->mode == MsiMarker) {
        if (!params || !params->count)
            return 1627;
        const MsiCell *p = msi_cell(params->token, 1);
        if (v->table->columns[v->filter].type & MsiStringType) {
            if (!p || !p->length)
                return 1627;
            value = sql_find_value(v->db, (MsiText){msi.pool + p->offset, p->length});
        } else {
            value = msi_integer(p);
            if (value == MsiNull)
                return 1627;
        }
    }
    // Capture the comparison value on execute, even if the caller then
    // disposes of or overwrites the record used for binding.
    v->bound = value;
    v->cursor = 0;
    v->active = 1;
    return 0;
}
static int sql_matches(const MsiSelect *v, unsigned r) {
    if (v->mode == MsiAll)
        return 1;
    const MsiColumn *col = v->table->columns + v->filter;
    u32 raw = msi_raw(v->table, r, v->filter);
    if (!raw)
        return 0;
    return v->bound == ((col->type & MsiStringType) ? raw : msi_number(raw, col->width));
}
static u32 msi_put_text(MsiObject *row, unsigned field, MsiText text) {
    return msi_put(row, field, MsiNull, text.s, text.n);
}
static u32 sql_row(MsiSelect *v, MsiObject *row, unsigned r) {
    for (unsigned i = 0; i < v->count; i++) {
        unsigned k = v->columns[i];
        const MsiColumn *col = v->table->columns + k;
        u32 raw = msi_raw(v->table, r, k);
        if (msi_object_type(col->type))
            return 50;
        u32 err = col->type & MsiStringType
                      ? msi_put_text(row, i + 1, v->db->strings[raw])
                      : msi_put(row, i + 1, msi_number(raw, col->width), 0, 0);
        if (err)
            return err;
        if (raw && (col->type & MsiStringType)) {
            MsiCell *cell = msi_cell(row->token, i + 1);
            if (cell)
                cell->size = msi_field_length(v->db, v->db->strings[raw]);
        }
    }
    return 0;
}
static u32 sql_metadata(MsiSelect *v, MsiObject *row, int types) {
    for (unsigned i = 0; i < v->count; i++) {
        const MsiColumn *col = v->table->columns + v->columns[i];
        MsiText value = col->name;
        u16 text[4];
        if (types) {
            unsigned type = col->type, size = type & 255;
            unsigned kind = type & MsiStringType ? ((type & 0x200) ? 'l' : 's') : 'i';
            if (msi_object_type(type))
                kind = 'v';
            text[0] = type & MsiOptional ? kind - 32 : kind;
            unsigned n = 1;
            if (size >= 100)
                text[n++] = '0' + size / 100;
            if (size >= 10)
                text[n++] = '0' + size / 10 % 10;
            text[n++] = '0' + size % 10;
            value = (MsiText){text, n};
        }
        u32 err = msi_put_text(row, i + 1, value);
        if (err)
            return err;
    }
    return 0;
}

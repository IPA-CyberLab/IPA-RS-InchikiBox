// Only a process-local external handler can consume messages. No text,
// action arguments or user data leave the interpreter. A zero result
// indicates that the message has not been handled by an external UI.
typedef struct {
    u64 handler, context;
    u32 filter;
} MsiHandler;
static struct {
    MsiHandler text, record;
    unsigned dispatching, wide;
    u32 borrowed;
} msi_ui;

static u32 msi_set_internal(u32 level, u64 parent) {
    u32 old = msi_ui_level;
    if (parent || (level && level != 1 && level != 2 && level != 3))
        return 0;
    if (level)
        msi_ui_level = level;
    return old;
}
static u64 msi_set_external(u64 proc, u32 mask, u64 context, int wide) {
    if (msi_ui.dispatching || borrowed_package)
        return 0;
    if (proc)
        access_at(proc, arm ? 4 : 1, X);
    u64 old = msi_ui.text.handler;
    msi_ui.text = proc ? (MsiHandler){proc, context, mask} : (MsiHandler){0};
    msi_ui.wide = wide;
    return old;
}
static u32 msi_set_record_ui(u64 proc, u32 mask, u64 context, u64 previous) {
    if (borrowed_package || action_caller)
        return 120;
    if (msi_ui.dispatching)
        return 50;
    if (proc)
        access_at(proc, arm ? 4 : 1, X);
    if (previous)
        save(previous, 8, msi_ui.record.handler);
    msi_ui.record = proc ? (MsiHandler){proc, context, mask} : (MsiHandler){0};
    return 0;
}
static u32 msi_notify_record(MsiObject *original, u32 type) {
    MsiObject *copy = msi_message_copy(original);
    if (!copy)
        return ~0u;
    msi_ui.dispatching = 1;
    msi_ui.borrowed = copy->token;
    u32 answer = call_guest4(msi_ui.record.handler, msi_ui.record.context, type, copy->token, 0);
    if (copy->token != msi_ui.borrowed)
        fail("installer callback record", msi_ui.borrowed);
    msi_ui.borrowed = msi_ui.dispatching = 0;
    msi_release(copy);
    return answer;
}
// For an authored field zero the positive number in field one may
// select a localized header. Prefer the package's own Error table.
static int msi_message_header(MsiSession *s, unsigned category, MsiText *result) {
    MsiData *db = msi_books + s->index;
    MsiTable *t = msi_table(db, MSI_LITERAL("Error"));
    if (t) {
        if (s->index == MsiBooks && msi_catalog_load(msi_external, db, t))
            return 0;
        if (t->rows && (!t->data || !msi_columns_limit(t, "Error Message", 1, 1, MsiRows)))
            return 0;
        for (unsigned i = 0; i < t->rows; i++)
            if (msi_int(t, i, 0) == (int)category) {
                *result = db->strings[msi_raw(t, i, 1)];
                return !!result->n;
            }
    }
    MsiText lang = msi_get(s, MSI_LITERAL("ProductLanguage"));
    if (msi_same(lang, MSI_LITERAL("1041")))
        *result = category == 1 ? MSI_LITERAL("エラー [1]。") :
                  category == 2 ? MSI_LITERAL("警告 [1]。") : MSI_LITERAL("情報 [1]。");
    else if (msi_same(lang, MSI_LITERAL("1033")))
        *result = category == 1 ? MSI_LITERAL("Error [1]. ") :
                  category == 2 ? MSI_LITERAL("Warning [1]. ") : MSI_LITERAL("Info [1]. ");
    else
        return 0;
    return 1;
}
static u32 msi_notify(u32 session, u32 type, u32 record) {
    MsiSession *s = msi_session(session);
    MsiObject *o = msi_lookup(record);
    if (!s || !o || o->kind != MsiRecord || msi_ui.dispatching)
        return ~0u;
    unsigned category = type >> 24;
    // No built-in dialogs, action scheduling, progress bar or host
    // logging. A numbered error without an explicit format requires
    // a separate message lookup, which is not implemented here.
    if (category < 1 || category > 4)
        return ~0u;
    if (category <= 2) {
        const MsiCell *f = msi_cell(record, 0);
        if (!f || !f->length)
            return ~0u;
    }
    // Mutate field zero even with a quiet or filtered UI. Reusing a
    // record repeats the prefix. USER has no numeric header.
    if (category != 3 && (int)msi_integer(msi_cell(record, 1)) > 0) {
        MsiText prefix;
        if (!msi_message_header(s, category, &prefix) || prefix.n > MsiStringMax)
            return ~0u;
        const MsiCell *format = msi_cell(record, 0);
        if (!format || !format->length || format->length > MsiStringMax - prefix.n)
            return ~0u;
        memcpy(msi.scratch, prefix.s, 2 * prefix.n);
        memcpy(msi.scratch + prefix.n, msi.pool + format->offset, 2 * format->length);
        if (msi_put(o, 0, MsiNull, msi.scratch, prefix.n + format->length))
            return ~0u;
    }
    // A zero reply passes this message to the independently filtered
    // string handler. The guest may have called other MSI APIs meanwhile.
    if (msi_ui.record.handler && (msi_ui.record.filter & (1u << category))) {
        u32 answer = msi_notify_record(o, type);
        if (answer)
            return answer;
        if (msi_lookup(record) != o || msi_session(session) != s)
            return ~0u;
    }
    if (!msi_ui.text.handler || !(msi_ui.text.filter & (1u << category)))
        return category == 4 || msi_ui_level == 2 ? 0 : ~0u;
    unsigned n;
    if (msi_render(s, o, &n))
        return ~0u;
    Block *block = allocate(2 * (n + 1), MsiCallbackText);
    if (!block)
        return ~0u;
    u64 text = address_of(block);
    u8 *dst = pool + block->offset;
    if (msi_ui.wide) {
        memcpy(dst, msi.scratch, 2 * n);
        encode(dst + 2 * n, 2, 0);
    } else {
        // The Japanese process code page needs at most two bytes per unit.
        for (unsigned i = 0; i < n; ++i) {
            unsigned used = encode_sjis(msi.scratch[i], dst);
            if (!used)
                *dst++ = '?';
            else
                dst += used;
        }
        *dst = 0;
    }
    msi_ui.dispatching = 1;
    u32 result = call_guest4(msi_ui.text.handler, msi_ui.text.context, type, text, 0);
    msi_ui.dispatching = 0;
    // A nested API may have moved the heap's metadata array.
    block = by_handle(text);
    if (!block || block->kind != MsiCallbackText)
        fail("installer callback buffer", text);
    discard(block);
    if (!result && category != 4 && msi_ui_level != 2)
        return ~0u;
    return result;
}
// A restart request belongs to this installer session only. A pending
// request makes installation fail before commit. No host power operations.
static u32 msi_set_mode(u32 session, u32 mode, int enable) {
    MsiSession *s = msi_session(session);
    if (!s)
        return 6;
    if (mode != 6 && mode != 7)
        return 87;
    u32 bit = 1u << mode;
    s->restart_flags = (s->restart_flags & ~bit) | (enable ? bit : 0);
    return 0;
}
static u32 msi_get_mode(u32 session, u32 mode) {
    MsiSession *s = msi_session(session);
    if (!s)
        return 0;
    if (script_floor)
        return session == script_package && mode == 16; // MSIRUNMODE_SCHEDULED
    const MsiInfoField *summary = msi_books[s->index].summary.field;
    switch (mode) {
    case 2:
        return !!msi_get(s, MSI_LITERAL("Installed")).n;
    case 3:
        return !msi_get(s, MSI_LITERAL("DISABLEROLLBACK")).n;
    case 6:
    case 7:
        return !!(s->restart_flags & (1u << mode));
    case 8:
        return !!(summary[15].number & 2);
    case 9:
        return !!(summary[15].number & 1);
    case 10:
        return !!msi_get(s, MSI_LITERAL("SHORTFILENAMES")).n;
    default:
        // No administrative or advertised phase.
        return 0;
    }
}

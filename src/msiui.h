// Only a process-local external handler can consume messages. No text,
// action arguments or user data leave the interpreter. A zero result
// indicates that the message has not been handled by an external UI.
static struct {
    u64 handler, context;
    u32 filter;
    unsigned dispatching;
} msi_ui;

static u32 msi_set_internal(u32 level, u64 parent) {
    u32 old = msi_ui_level;
    if (parent || (level && level != 1 && level != 2 && level != 3))
        return 0;
    if (level)
        msi_ui_level = level;
    return old;
}
static u64 msi_set_external(u64 proc, u32 mask, u64 context) {
    if (msi_ui.dispatching || borrowed_package)
        return 0;
    if (proc)
        access_at(proc, arm ? 4 : 1, X);
    u64 old = msi_ui.handler;
    msi_ui.handler = proc;
    msi_ui.filter = proc ? mask : 0;
    msi_ui.context = proc ? context : 0;
    return old;
}
static u32 msi_notify(u32 session, u32 type, u32 record) {
    MsiSession *s = msi_session(session);
    MsiObject *o = msi_lookup(record);
    if (!s || !o || o->kind != MsiRecord || msi_ui.dispatching)
        return ~0u;
    unsigned category = type >> 24;
    // INFO and USER messages with a field-zero format. No built-in
    // dialogs, action scheduling, progress bar or host logging.
    if (category != 3 && category != 4)
        return ~0u;
    // A positive INFO message number changes field zero itself, even
    // with a quiet or filtered UI. Reusing a record repeats the prefix.
    if (category == 4 && (int)msi_integer(msi_cell(record, 1)) > 0) {
        if (!msi_same(msi_get(s, MSI_LITERAL("ProductLanguage")), MSI_LITERAL("1041")))
            return ~0u;
        MsiText prefix = MSI_LITERAL("情報 [1]。");
        const MsiCell *format = msi_cell(record, 0);
        if (!format || !format->length || format->length > MsiStringMax - prefix.n)
            return ~0u;
        memcpy(msi.scratch, prefix.s, 2 * prefix.n);
        memcpy(msi.scratch + prefix.n, msi.pool + format->offset, 2 * format->length);
        if (msi_put(o, 0, MsiNull, msi.scratch, prefix.n + format->length))
            return ~0u;
    }
    if (!msi_ui.handler || !(msi_ui.filter & (1u << category)))
        return category == 4 || msi_ui_level == 2 ? 0 : ~0u;
    unsigned n;
    if (msi_render(s, o, &n))
        return ~0u;
    Block *block = allocate(2 * (n + 1), MsiCallbackText);
    if (!block)
        return ~0u;
    u64 text = address_of(block);
    memcpy(pool + block->offset, msi.scratch, 2 * n);
    msi_ui.dispatching = 1;
    u32 result = call_guest4(msi_ui.handler, msi_ui.context, type, text, 0);
    msi_ui.dispatching = 0;
    // A nested API may have moved the heap's metadata array.
    block = by_handle(text);
    if (!block || block->kind != MsiCallbackText)
        fail("installer callback buffer", text);
    discard(block);
    if (!result && category == 3 && msi_ui_level != 2)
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
        // No administrative, advertised, or deferred phase.
        return 0;
    }
}

// MsiGetLastErrorRecord is a process property, not the Win32 thread
// error. Never retain a guest pointer, a live view or an MSIHANDLE.
// A borrowed action has a separate scope even when it shares a worker.
static u32 borrowed_package;
typedef struct {
    unsigned code, key_n, query_n;
    u16 key[MsiStringMax], query[MsiStringMax];
} MsiPending;
static MsiPending pending_msi[2];
static MsiPending *msi_error_scope(void) {
    return pending_msi + !!borrowed_package;
}
static void msi_borrow(u32 token) {
    pending_msi[1].code = 0;
    borrowed_package = token;
}
// Only documented updating calls clear the pending record. Calls such
// as MsiGetProperty and reading or closing a record leave it in place.
static void msi_error_begin(unsigned id) {
    switch (id) {
    case ApiMsiDatabaseOpenViewA:
    case ApiMsiDatabaseOpenViewW:
    case ApiMsiViewExecute:
    case ApiMsiViewModify:
    case ApiMsiRecordSetStreamA:
    case ApiMsiRecordSetStreamW:
    case ApiMsiGetSummaryInformationA:
    case ApiMsiGetSummaryInformationW:
    case ApiMsiGetSourcePathA:
    case ApiMsiGetSourcePathW:
    case ApiMsiGetTargetPathA:
    case ApiMsiGetTargetPathW:
    case ApiMsiSetTargetPathA:
    case ApiMsiSetTargetPathW:
    case ApiMsiGetComponentStateA:
    case ApiMsiGetComponentStateW:
    case ApiMsiSetComponentStateA:
    case ApiMsiSetComponentStateW:
    case ApiMsiGetFeatureValidStatesA:
    case ApiMsiGetFeatureValidStatesW:
    case ApiMsiGetFeatureStateA:
    case ApiMsiGetFeatureStateW:
    case ApiMsiSetFeatureStateA:
    case ApiMsiSetFeatureStateW:
    case ApiMsiGetFeatureCostA:
    case ApiMsiGetFeatureCostW:
    case ApiMsiSetInstallLevel:
        msi_error_scope()->code = 0;
        break;
    }
}
static u32 msi_failure(u32 result, unsigned code, MsiText key, MsiText query) {
    if (!code || key.n > MsiStringMax || query.n > MsiStringMax)
        return result;
    MsiPending *p = msi_error_scope();
    p->code = code;
    p->key_n = key.n;
    p->query_n = query.n;
    if (key.n)
        memcpy(p->key, key.s, 2 * key.n);
    if (query.n)
        memcpy(p->query, query.s, 2 * query.n);
    return result;
}
static u32 msi_missing(u32 result, unsigned code, MsiText key) {
    return msi_failure(result, code, key, (MsiText){0});
}
static u32 msi_last_record(void) {
    MsiPending *p = msi_error_scope();
    unsigned code = p->code;
    if (!code)
        return 0;
    p->code = 0;
    // Database errors have a null database field in the observed
    // in-memory views. Missing FROM has the SQL in field 3, not 4.
    MsiObject *o = msi_create(MsiRecord, p->query_n ? 4 : 2);
    if (!o)
        return 0;
    if (msi_put(o, 1, code, 0, 0) ||
        (p->key_n && msi_put(o, p->query_n ? 3 : 2, MsiNull, p->key, p->key_n)) ||
        (p->query_n && msi_put(o, p->key_n ? 4 : 3, MsiNull, p->query, p->query_n))) {
        msi_release(o);
        return 0;
    }
    return o->token;
}

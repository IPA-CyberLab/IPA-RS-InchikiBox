// WerGetFlags and WerSetFlags return HRESULTs. This profile never sends
// data or starts an error reporting UI. Queueing and uploads are unsupported.
static u32 fault_settings(unsigned id, const u64 *a) {
    int set = id == ApiWerSetFlags;
    if (!set && !a[1])
        return 0x80070057u;
    if (!set)
        access_at(a[1], 4, W);
    Message m = {.op = ProcessInfo,
                 .a = set ? ChangeFaultFlags : QueryFaultFlags,
                 .b = set ? (u32)a[0] : 0,
                 .value = set ? ~0ul : a[0]};
    u32 prior = last_error;
    u32 status = rpc(&m) ? 0 : 0x80070000u | (last_error & 65535);
    last_error = prior;
    if (!status) {
        if (set)
            fault_flags = m.b;
        else
            save(a[1], 4, m.b);
    }
    return status;
}
static u32 process_boost(unsigned id, const u64 *a) {
    int set = id == ApiSetProcessPriorityBoost;
    if (!set && !a[1])
        return error(87);
    Message m = {.op = ProcessInfo,
                 .a = set ? ChangeProcessBoost : QueryProcessBoost,
                 .b = set && (u32)a[1],
                 .value = a[0]};
    if (!rpc(&m))
        return 0;
    if (set) {
        disable_process_boost = m.b;
        if (disable_process_boost)
            for (unsigned i = 0; i < thread_count; i++)
                threads[i].io_ready = 0;
    } else
        save(a[1], 4, m.b);
    return 1;
}

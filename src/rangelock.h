// Queue only lock acquisitions. UnlockFileEx supplies a 64-bit offset
// through OVERLAPPED, but releasing a lock is a synchronous operation.
static u32 acquire_bytes(u64 h, u64 event, int context, AsyncRequest r, LockRange range) {
    u32 bytes = 0, status = 0, saved = last_error;
    u32 err = issue_async(r, h, event, context, 0, &bytes, &status, &range);
    if (err == 997) {
        if (status == WatchBlocking) {
            if (nesting || in_callback)
                fail("blocking file lock inside notification", running);
            last_error = saved;
            return block_until(WATCH_WAIT, 0, 0xffffffffu);
        }
        return r.native ? OverlapPending : error(err);
    }
    if (err) {
        // NT uses a distinct status for a failed acquisition and a
        // conflicting read/write. Both translate to ERROR_LOCK_VIOLATION.
        if (err == 33) {
            save(r.block + 8, 8, 0);
            save(r.block, r.native ? 4 : 8, 0xc0000055u);
        }
        return r.native ? (err == 33 ? 0xc0000055u : native_error(err)) : error(err);
    }
    return r.native ? status : 1;
}
static int change_bytes(unsigned id, const u64 *a) {
    int unlock = id == ApiUnlockFile || id == ApiUnlockFileEx;
    if (id == ApiLockFile || id == ApiUnlockFile) {
        u32 action = unlock ? RangeRelease : RangeTry | RangeExclusive;
        return request_byte_range(a[0], action, (u32)a[1] | (a[2] << 32), (u32)a[3] | (a[4] << 32));
    }
    unsigned low = unlock ? 2 : 3;
    u64 ov = a[low + 2];
    if (!ov || (u32)a[low - 1] || (!unlock && (u32)a[1] > 3))
        return error(87);
    access_at(ov, 32, R);
    access_at(ov, 16, W);
    u64 pos = load(ov + 16, 8), length = (u32)a[low] | (a[low + 1] << 32);
    if (unlock) {
        int ok = request_byte_range(a[0], RangeRelease, pos, length);
        if (ok || last_error == 158) {
            save(ov + 8, 8, 0);
            save(ov, 8, ok ? 0 : native_error(last_error));
        }
        return ok;
    }
    u64 tag = load(ov + 24, 8);
    AsyncRequest r = {.block = ov, .context = ov, .thread = running, .op = QueueRangeLock};
    return acquire_bytes(a[0], tag & ~1ul, !(tag & 1), r, (LockRange){pos, length, (u32)a[1]});
}

static void check_exception_record(u64 p, int mode) {
    if (!p)
        fail("missing EXCEPTION_RECORD", p);
    access_at(p, RecordBytes, mode);
    u32 count = load(p + 24, 4);
    if (count > 15)
        fail("invalid EXCEPTION_RECORD count", count);
}
// Only report a small numeric fast-fail reason. Never print the
// exception arguments, user pointers, or the application context.
static void report_fast_fail(u64 reason) {
    say("inchiki: fast-fail 0xc0000409");
    if (reason <= 255) {
        say(" reason=");
        hex(reason);
    }
    if (attach_issue.active && attach_issue.service && attach_issue.service <= ApiCount) {
        say(" last-error=");
        say(services[attach_issue.service - 1].name);
        say("/");
        hex(attach_issue.code);
    }
    say("\n");
}
// Public direct call: unlike dispatch_exception this returns a disposition
// to the caller. It neither terminates the process nor resumes the context.
static u32 unhandled_filter(u64 info) {
    if (!info)
        fail("missing EXCEPTION_POINTERS", info);
    access_at(info, 16, R);
    u64 record = load(info, 8), context = load(info + 8, 8);
    check_exception_record(record, R);
    if (!context || (context & 15))
        fail("UnhandledExceptionFilter CONTEXT alignment", context);
    access_at(context, context_bytes(), R);
    if (top_filter) {
        if (++exception_depth > 4)
            fail("UnhandledExceptionFilter recursion", exception_depth);
        u32 action = call_guest4(top_filter, info, 0, 0, 0);
        exception_depth--;
        if (action == 1 || action == 0xffffffffu)
            return action;
        if (action)
            fail("invalid unhandled exception filter result", action);
    }
    if (((process_error_mode | threads[running].error_mode) & 2u) || (fault_flags & 32u))
        return 1; // SEM_NOGPFAULTERRORBOX, no debugger
    if (load(record, 4) == GuestFailFast)
        report_fast_fail(load(record + 24, 4) ? load(record + 32, 8) : ~0ul);
    fail("UnhandledExceptionFilter requires error reporting UI", load(record, 4));
}
static void explicit_unwind(unsigned api, const u64 *a) {
    if (nesting || exception_depth || in_callback)
        fail("nested RtlUnwindEx is unsupported", pc);
    if (!a[0])
        fail("RtlUnwindEx exit unwind is unsupported", pc);
    if (a[0] - STACK_AT(running) > StackSize || (a[0] & 7))
        fail(api == ApiRtlUnwind ? "RtlUnwind target frame" : "RtlUnwindEx target frame", a[0]);
    if (!a[1] || (arm && (a[1] & 3)))
        fail("RtlUnwindEx target alignment", a[1]);
    access_at(a[1], arm ? 4 : 1, X);
    if (a[2]) {
        check_exception_record(a[2], R | W);
        Module *target = module_at(a[1]);
        // Only empty guarded jump tables can currently be loaded.
        if (target && (target->guard_flags & 0x10000) && load(a[2], 4) == 0x80000026)
            fail("no Guard CF long jump targets", a[1]);
    }
    u64 context = 0;
    if (api == ApiRtlUnwindEx) {
        if (a[5])
            fail("RtlUnwindEx history table is unsupported", a[5]);
        context = a[4];
        if (!context || (context & 15))
            fail("RtlUnwindEx CONTEXT alignment", context);
        access_at(context, context_bytes(), W);
        if (a[2] && security_overlap(a[2], RecordBytes, context, context_bytes()))
            fail("RtlUnwindEx overlapping records", context);
    }
    u8 original[X64ContextBytes];
    capture_context(original, caller_pc(), caller_sp());
    ExplicitUnwind request = {a[0], a[1], a[3], context, a[2]};
    if (trace_frames(0, original, 1, 0, &request) != EnteredHandler)
        fail("RtlUnwindEx target frame not found", a[0]);
}
// WER transport and external debugging are unavailable. A fail-fast
// request terminates this guest without SEH, vectored or DLL notifications.
static _Noreturn void guest_fail_fast(const u64 *a) {
    u32 flags = a[2];
    if (flags & ~1u)
        fail("unsupported RaiseFailFastException flags", flags);
    u8 record[RecordBytes] = {0};
    if (a[0]) {
        check_exception_record(a[0], R);
        memcpy(record, access_at(a[0], RecordBytes, R), RecordBytes);
    } else {
        encode(record, 4, 0xc0000602u);
        encode(record + 4, 4, 1);
    }
    if (flags & 1)
        encode(record + 16, 8, caller_pc());
    if (a[1]) {
        if (a[1] & 15)
            fail("RaiseFailFastException CONTEXT alignment", a[1]);
        access_at(a[1], context_bytes(), R);
    }
    finish_process(decode(record, 4));
}

// Vectored handlers belong to a guest process. They run as guest code on
// its current thread, without host signals or host exception callbacks.
enum { MaxVectored = 16, RecordBytes = 152 };
typedef struct {
    u64 token, target;
} Vectored;
static Vectored handlers[MaxVectored], continuations[MaxVectored];
static unsigned exception_depth, continue_count;
static u64 next_handler = 0x90000000;
static void validate_filter(u64 address) {
    if (arm && address % 4)
        fail("unaligned exception handler", address);
    access_at(address, arm ? 4 : 1, X);
}
static u64 exception_api(unsigned id, u64 *a) {
    if (id == ApiSetUnhandledExceptionFilter) {
        u64 previous = top_filter;
        if (a[0])
            validate_filter(a[0]);
        top_filter = a[0];
        return previous;
    }
    // Win32 and RTL registrations share one list for each phase.
    // A token may cross the API boundary, but never the phase boundary.
    if (id == ApiRtlAddVectoredExceptionHandler)
        id = ApiAddVectoredExceptionHandler;
    else if (id == ApiRtlAddVectoredContinueHandler)
        id = ApiAddVectoredContinueHandler;
    else if (id == ApiRtlRemoveVectoredExceptionHandler)
        id = ApiRemoveVectoredExceptionHandler;
    else if (id == ApiRtlRemoveVectoredContinueHandler)
        id = ApiRemoveVectoredContinueHandler;
    int resume = id == ApiAddVectoredContinueHandler || id == ApiRemoveVectoredContinueHandler;
    Vectored *list = resume ? continuations : handlers;
    unsigned *n = resume ? &continue_count : &handler_count;
    if (id == ApiAddVectoredExceptionHandler || id == ApiAddVectoredContinueHandler) {
        if (!a[1] || *n == MaxVectored)
            return 0;
        validate_filter(a[1]);
        unsigned at = (u32)a[0] ? 0 : *n;
        if (at < *n)
            memmove(list + 1, list, *n * sizeof(*list));
        list[at] = (Vectored){++next_handler, a[1]};
        (*n)++;
        return next_handler;
    }
    if (id != ApiRemoveVectoredExceptionHandler && id != ApiRemoveVectoredContinueHandler)
        fail("exception API", id);
    for (unsigned i = 0; i < *n; i++)
        if (list[i].token == a[0]) {
            (*n)--;
            memmove(list + i, list + i + 1, (*n - i) * sizeof(*list));
            return 1;
        }
    return 0;
}
static int dispatch_vectors(Vectored *list, const unsigned *size, u64 info) {
    // Snapshot identity, then recheck liveness. A handler can remove a
    // later one or install a handler for a subsequent exception.
    u64 order[MaxVectored];
    unsigned n = *size;
    for (unsigned i = 0; i < n; i++)
        order[i] = list[i].token;
    for (unsigned i = 0; i < n; i++) {
        unsigned j = 0;
        while (j < *size && list[j].token != order[i])
            j++;
        if (j == *size)
            continue;
        u32 result = call_guest4(list[j].target, info, 0, 0, 0);
        if (result == 0xffffffffu)
            return 1;
        if (result)
            fail("invalid vectored handler result", result);
    }
    return 0;
}
static int permitted_resume(u64 ip, u64 sp) {
    return same_active_stack(sp) &&
           (!arm || !((sp & 15) || (ip & 3)));
}
static void continue_guest(const u8 *ctx) {
    u64 ip = decode(ctx + ctx_pc(), 8), sp = decode(ctx + ctx_sp(), 8);
    unsigned flags = decode(ctx + (arm ? 0 : 48), 4);
    if (flags != (arm ? 0x400007u : 0x10000bu))
        fail("unsupported exception context flags", flags);
    if (!permitted_resume(ip, sp))
        fail("invalid exception resume stack or alignment", sp);
    access_at(ip, arm ? 4 : 1, X);
    for (unsigned r = 0; r < (arm ? 31u : 16u); r++)
        reg[r] = decode(ctx + ctx_gpr(r), 8);
    reg[arm ? 31 : 4] = sp;
    pc = ip;
    memcpy(vectors, ctx + ctx_vec(0), arm ? 512 : 256);
    if (arm) {
        unsigned nzcv = decode(ctx + 4, 4);
        set_fpcr(decode(ctx + 784, 4));
        set_fpsr(decode(ctx + 788, 4));
        if (nzcv & 0x0fffffff)
            fail("unsupported ARM64 state", nzcv);
        set_arm_nzcv(nzcv);
    } else {
        unsigned bits = decode(ctx + 68, 4);
        if ((bits & ~X64Changeable) != 0x202 || decode(ctx + 52, 4) != decode(ctx + 280, 4))
            fail("unsupported x64 exception flags or MXCSR", bits);
        if (!restore_fx_header(&fpu, ctx + 256, 0))
            fail("unsupported x64 exception floating-point state", decode(ctx + 256, 4));
        set_x64_status(bits);
    }
    exclusive_bytes = 0;
}
#include "seh.h"
// Only name the access kind and the guest range. Snapshot the host-side
// classification before invoking any guest handler, including nested ones.
typedef struct {
    const char *range;
    u64 kind, address;
    LookupIssue lookup;
} FaultReport;
static void report_attach_error(void) {
    if (attach_issue.active && attach_issue.service && attach_issue.service <= ApiCount) {
        say(" last-error=");
        say(services[attach_issue.service - 1].name);
        say("/");
        hex(attach_issue.code);
        if (attach_issue.limit) {
            say(" limit=");
            say(attach_issue.limit);
        }
    }
}
static void report_denial(FaultReport fault) {
    if (!fault.range)
        return;
    diagnostic("inchiki: access denied ", 1);
    say(fault.kind == 8 ? "execute " : fault.kind ? "write " : "read ");
    say(fault.range);
    if (fault.address < Page)
        say(" null-page");
    else if (fault.address - SHARED_USER < Page) {
        // Only the offset in the public Windows user data page.
        say(" shared-user-data+");
        hex(fault.address - SHARED_USER);
    }
    if (fault.kind == 8 && fault.address < Page) {
        if (fault.lookup.library) {
            say(" missing-library=");
            say(fault.lookup.library);
        }
        if (fault.lookup.first_owner &&
            (fault.lookup.first_owner != fault.lookup.owner ||
             fault.lookup.first_symbol != fault.lookup.symbol)) {
            say(" first-missing-export=");
            say(fault.lookup.first_owner);
            say("!");
            say(fault.lookup.first_symbol);
        }
        if (fault.lookup.owner && fault.lookup.symbol) {
            say(" missing-export=");
            say(fault.lookup.owner);
            say("!");
            say(fault.lookup.symbol);
        }
        if (fault.lookup.failed && fault.lookup.failed <= ApiCount) {
            say(" prior-error=");
            say(services[fault.lookup.failed - 1].name);
            say("/");
            hex(fault.lookup.code);
        }
    }
    report_attach_error();
    say("\n");
}
static void dispatch_exception(u32 code, u32 flags, u32 count, const u8 *parameters, u64 address,
                               u64 ip, u64 sp, u64 parent) {
    if ((flags & ~0x81u) || count > 15 || (count && !parameters))
        fail("invalid RaiseException parameters", count);
    FaultReport denial = {0};
    if ((code == GuestAccess || code == GuestGuard) && count == 2 &&
        parameters == (const u8 *)access_parameters)
        denial = (FaultReport){access_reason, access_parameters[0], access_parameters[1],
                               lookup_issues[running]};
    if (++exception_depth > 4)
        fail("nested exception limit", code);
    unsigned area = 16 + 160 + context_bytes();
    u64 top = reg[arm ? 31 : 4];
    if (!guest_stack_room(top, area + 512))
        fail("exception stack", top);
    u64 info = (top - area) & ~15ul, record = info + 16, ctx = record + 160;
    u8 args[120];
    if (count)
        memcpy(args, parameters, count * 8);
    save(info, 8, record);
    save(info + 8, 8, ctx);
    memset(access_at(record, RecordBytes, W), 0, RecordBytes);
    save(record, 4, code);
    save(record + 4, 4, flags);
    save(record + 8, 8, parent);
    save(record + 16, 8, address);
    save(record + 24, 4, count);
    if (count)
        memcpy(access_at(record + 32, count * 8, W), args, count * 8);
    capture_context(access_at(ctx, context_bytes(), W), ip, sp);
    reg[arm ? 31 : 4] = info;
    exclusive_bytes = 0;
    int handled = dispatch_vectors(handlers, &handler_count, info);
    if (!handled && (has_scopes || top_filter)) {
        int route = search_frames(info, access_at(ctx, context_bytes(), R), flags & 0x80, code);
        if (route == EnteredHandler) {
            exception_depth--;
            return;
        }
        if (route == ResumeFault)
            handled = 1;
        else if (top_filter && route == AtRoot) {
            u32 result = call_guest4(top_filter, info, 0, 0, 0);
            if (result == 1)
                finish_process(code);
            if (result && result != 0xffffffffu)
                fail("invalid unhandled exception filter result", result);
            handled = result != 0;
        } else if (top_filter) {
            say("inchiki: exception cannot unwind to thread entry ");
            hex(code);
            say("\n");
            finish_process(code);
        }
    }
    if (!handled) {
        report_denial(denial);
        fail(code == GuestDivide ? "unhandled x64 divide exception" : "unhandled guest exception",
             code);
    }
    if (flags & 1u) {
        if (code == 0xc0000025u)
            fail("cannot resume noncontinuable exception", code);
        dispatch_exception(0xc0000025u, 1, 0, 0, address, ip, sp, record);
        fail("noncontinuable exception", code);
    }
    dispatch_vectors(continuations, &continue_count, info);
    const u8 *continuation = access_at(ctx, context_bytes(), R);
    // A handler may request an invalid return after a real access fault.
    // Preserve the original classification, even if the handler overwrote
    // the guest exception record. Never resume on an invalid stack.
    if (!permitted_resume(decode(continuation + ctx_pc(), 8),
                          decode(continuation + ctx_sp(), 8)))
        report_denial(denial);
    continue_guest(continuation);
    exception_depth--;
}

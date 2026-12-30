// Each runtime has its own exit list. A caller-owned _onexit_table_t is
// an opaque 24-byte value in Win64 memory. Only a table index, a generation
// and a count cross that boundary. Callback targets stay in the worker.
enum { ExitTables = 32, ExitEntries = 1024 };
typedef struct {
    u64 address, generation;
    unsigned head, count;
    int draining;
} ExitTable;
static ExitTable caller_tables[ExitTables], normal_exit[2], quick_callbacks;
static u64 exit_generation, purecall_handler;
// This slot is supplied by the executable startup routine. It is
// independent of the PE loader's TLS directory and thread notifications.
static u64 crt_tls_destructor;
static int crt_tls_draining;
static u32 crt_app_type;
static struct {
    u64 target;
    unsigned next;
} exit_entries[ExitEntries];
static unsigned exit_high, exit_unused;
static void exit_snapshot(ExitTable *t, int write) {
    if (!t->address)
        return;
    u64 marker[] = {1u + (unsigned)(t - caller_tables), t->generation, t->count};
    for (unsigned i = 0; i < 3; i++) {
        u64 at = t->address + i * 8;
        if (write)
            save(at, 8, marker[i]);
        else if (load(at, 8) != marker[i])
            fail("changed CRT onexit table", t->address);
    }
}
static ExitTable *exit_find(u64 address, int initialize) {
    if (!address)
        return 0;
    io_buffer(address, 24, R | W);
    ExitTable *empty = 0;
    for (unsigned i = 0; i < ExitTables; i++) {
        ExitTable *t = caller_tables + i;
        if (!t->address) {
            if (!empty)
                empty = t;
        } else if (t->address == address) {
            exit_snapshot(t, 0);
            return t;
        } else if (address - t->address < 24 || t->address - address < 24)
            return 0;
    }
    if (!initialize || !empty)
        return 0;
    *empty = (ExitTable){.address = address, .generation = ++exit_generation};
    exit_snapshot(empty, 1);
    return empty;
}
static int exit_push(ExitTable *t, u64 target) {
    if (!t || !target || (arm && (target & 3)))
        return -1;
    access_at(target, arm ? 4 : 1, X);
    unsigned slot;
    if (exit_unused) {
        slot = exit_unused - 1;
        exit_unused = exit_entries[slot].next;
    } else {
        if (exit_high >= ExitEntries)
            return -1;
        slot = exit_high++;
    }
    exit_entries[slot].target = target;
    exit_entries[slot].next = t->head;
    t->head = slot + 1;
    t->count++;
    exit_snapshot(t, 1);
    return 0;
}
static int exit_run(ExitTable *t) {
    if (!t || t->draining)
        return -1;
    t->draining = 1;
    while (t->head) {
        unsigned slot = t->head - 1;
        u64 target = exit_entries[slot].target;
        // Remove the entry before entering guest code. It may run a
        // different table or register another callback.
        t->head = exit_entries[slot].next;
        t->count--;
        exit_entries[slot].next = exit_unused;
        exit_unused = slot + 1;
        exit_snapshot(t, 1);
        access_at(target, arm ? 4 : 1, X);
        call_guest4(target, 0, 0, 0, 0);
        exit_snapshot(t, 0);
    }
    if (t->address)
        for (unsigned i = 0; i < 3; i++)
            save(t->address + i * 8, 8, 0);
    *t = (ExitTable){0};
    return 0;
}
static void exit_streams(int legacy) {
    if (legacy) {
        // The legacy runtime has only unbuffered standard streams.
        for (unsigned i = 1; i < CrtStreams; i++)
            if (crt_stream_locks[i].depth || has_waiters(crt_stream_locks + i))
                fail("contended MSVCRT stream on exit", i);
        if (crt_streams)
            crt_flush(0);
        return;
    }
    for (unsigned i = 0; i < UcrtPorts; i++) {
        UcrtPort *p = ucrt_ports + i;
        if (!p->active || !p->stream)
            continue;
        if (p->guard.depth || has_waiters(&p->guard))
            fail("contended UCRT stream on exit", i);
        ucrt_flush_port(p);
        // The standard handles are borrowed from the process. Other
        // handles belong to this FILE and releasing them ends its share.
        if (p->handle >= FirstFile)
            invoke(ApiCloseHandle, p->handle, 0, 0, 0, 0);
        p->active = p->stream = 0;
    }
}
static void crt_cleanup(unsigned id) {
    int legacy = services[id].module == Msvcrt;
    if (id == Apiquick_exit) {
        if (exit_run(&quick_callbacks))
            fail("recursive quick_exit", pc);
    } else if (id == Apiexit || id == ApiLegacyExit || id == Api_cexit || id == ApiLegacyCexit) {
        if (!legacy && crt_tls_destructor) {
            u64 target = crt_tls_destructor;
            if (crt_tls_draining)
                fail("recursive UCRT TLS cleanup", target);
            access_at(target, arm ? 4 : 1, X);
            crt_tls_draining = 1;
            call_guest4(target, 0, 0, 0, 0);
            crt_tls_draining = 0;
        }
        if (exit_run(normal_exit + legacy))
            fail("recursive CRT exit", pc);
        exit_streams(legacy);
    }
    // _exit, _Exit and _c_exit skip both callback lists and I/O cleanup.
}
static u64 crt_begin_worker(unsigned id, const u64 *a) {
    int basic = id == Api_beginthread || id == ApiLegacyBegin;
    int legacy = services[id].module == Msvcrt;
    // Both CRT entry points have a 32-bit stack size on Win64. Only
    // _beginthreadex has a security argument, flags and a thread ID.
    u64 args[] = {basic ? 0 : a[0],      (u32)a[1],       basic ? a[0] : a[2], basic ? a[2] : a[3],
                  basic ? 0 : (u32)a[4], basic ? 0 : a[5]};
    u64 handle = 0;
    if (!args[2] || (args[4] & ~(4ul | StackReserveFlag)))
        error(87);
    else
        handle = create_thread(args);
    if (!handle) {
        unsigned problem = last_error == 87 ? 22 : last_error == 5 ? 13 : 11;
        if (legacy)
            crt_error(problem);
        else {
            universal_error(problem);
            save(universal_errors() + 4, 4, last_error);
        }
        return basic ? ~0ul : 0;
    }
    GuestThread *t = thread_object(handle);
    if (!t)
        fail("unpublished CRT thread", handle);
    t->crt_owned_handle = basic ? handle : 0;
    return handle;
}
static void crt_return_thread(u32 status) {
    // _beginthread starts a void function. Its original handle closes
    // before the thread is signalled. Duplicates are separate references.
    u64 handle = threads[running].crt_owned_handle;
    if (handle) {
        if (threads[running].open)
            close_thread(handle);
        threads[running].crt_owned_handle = 0;
        status = 0;
    }
    end_thread(status);
}
static int crt_lifecycle(unsigned id, const u64 *a, u64 *value) {
    u64 arg = a[0];
    *value = 0;
    switch (id) {
    case Api_beginthread:
    case Api_beginthreadex:
    case ApiLegacyBegin:
    case ApiLegacyBeginEx:
        *value = crt_begin_worker(id, a);
        break;
    case Api_endthread:
    case Api_endthreadex:
    case ApiLegacyEnd:
    case ApiLegacyEndEx:
        if (nesting)
            fail("CRT thread exit inside guest callback", id);
        if (id == Api_endthread || id == ApiLegacyEnd)
            crt_return_thread(0);
        else
            end_thread(arg);
        return 0;
    case Api_initialize_onexit_table:
        *value = exit_find(arg, 1) ? 0 : 0xffffffffu;
        break;
    case Api_register_onexit_function:
        *value = (u32)exit_push(exit_find(arg, 0), a[1]);
        break;
    case Api_execute_onexit_table:
        *value = (u32)exit_run(exit_find(arg, 0));
        break;
    case Api_crt_atexit:
    case Api_crt_at_quick_exit:
        *value = (u32)exit_push(id == Api_crt_atexit ? normal_exit : &quick_callbacks, arg);
        break;
    case Apiatexit:
        *value = (u32)exit_push(normal_exit + 1, arg);
        break;
    case Api_onexit:
        *value = exit_push(normal_exit + 1, arg) ? 0 : arg;
        break;
    case Api_cexit:
    case Api_c_exit:
    case ApiLegacyCexit:
    case ApiLegacyMinimal:
        crt_cleanup(id);
        break;
    case Apiexit:
    case Api_exit:
    case Api_Exit:
    case Apiquick_exit:
    case ApiLegacyExit:
    case ApiLegacyImmediate:
        crt_cleanup(id);
        exit_process(arg);
        return 0;
    case Api_set_app_type:
        if ((u32)arg > 2)
            fail("unsupported CRT application type", arg);
        crt_app_type = arg;
        break;
    case Api_query_app_type:
        *value = crt_app_type;
        break;
    case Api_register_thread_local_exe_atexit_callback:
        if (crt_tls_draining || crt_tls_destructor)
            fail("repeated CRT TLS registration", arg);
        access_at(arg, arm ? 4 : 1, X);
        crt_tls_destructor = arg;
        break;
    case Api__p__commode:
        *value = startup_address(StartupCommit);
        break;
    case Api_query_new_mode:
    case Api_set_new_mode:
        *value = ucrt_new_mode;
        if (id == Api_set_new_mode) {
            if ((u32)arg > 1) {
                universal_error(22);
                *value = 0xffffffffu;
            } else
                ucrt_new_mode = arg;
        }
        break;
    case Api_get_purecall_handler:
    case Api_set_purecall_handler:
    case Api_query_new_handler:
    case Api_set_new_handler: {
        int pure = id == Api_get_purecall_handler || id == Api_set_purecall_handler;
        u64 *slot = pure ? &purecall_handler : &ucrt_new_handler;
        *value = *slot;
        if (id == Api_set_new_handler || id == Api_set_purecall_handler) {
            if (arg)
                access_at(arg, arm ? 4 : 1, X);
            *slot = arg;
        }
        break;
    }
    default:
        fail("unsupported CRT lifecycle call", id);
    }
    return 1;
}

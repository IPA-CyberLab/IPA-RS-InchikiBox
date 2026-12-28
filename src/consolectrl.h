// One guest console and one process. Never send host signals or deliver a
// request to a process outside the caller's own console.
enum { ConsoleHandlerLimit = 32 };
typedef struct {
    u64 handlers[ConsoleHandlerLimit];
    unsigned count, active, signal;
} ControlJob;
static ControlJob control_jobs[ThreadLimit];
static u64 ctrl_handlers[ConsoleHandlerLimit];
static unsigned ctrl_count, ignore_ctrl_c;
static u32 change_control_handler(u64 function, u32 add) {
    if (!function) {
        ignore_ctrl_c = !!add;
        return 1;
    }
    if (add) {
        if ((arm && (function & 3)) || ctrl_count == ConsoleHandlerLimit)
            return error(ctrl_count == ConsoleHandlerLimit ? 8 : 87);
        access_at(function, arm ? 4 : 1, X);
        ctrl_handlers[ctrl_count++] = function;
        return 1;
    }
    for (unsigned i = ctrl_count; i; i--)
        if (ctrl_handlers[i - 1] == function) {
            memmove(ctrl_handlers + i - 1, ctrl_handlers + i, (ctrl_count - i) * 8);
            ctrl_handlers[--ctrl_count] = 0;
            return 1;
        }
    return error(87);
}
static u32 control_request(unsigned id, const u64 *a) {
    if (exe.subsystem != 3)
        return error(6);
    if (id == ApiSetConsoleCtrlHandler)
        return change_control_handler(a[0], (u32)a[1]);
    u32 signal = a[0];
    if (signal > 1)
        return error(87);
    if ((u32)a[1] || clients != 1 || nesting || in_callback)
        return error(50);
    if (!signal && ignore_ctrl_c)
        return 1;
    u64 args[] = {0, 0, CTRL_GATE, signal, 0, 0};
    u64 handle = prepare_guest_thread(args);
    if (!handle)
        return 0;
    unsigned index = (handle - ThreadHandle) / 4;
    ControlJob *job = control_jobs + index;
    job->count = ctrl_count;
    job->active = 1;
    job->signal = signal;
    memcpy(job->handlers, ctrl_handlers, ctrl_count * 8);
    close_thread(handle);
    return 1;
}
// A dedicated guest thread runs the snapshot newest first. A handler
// can block, alter future registrations or explicitly exit this thread.
static void next_control_handler(void) {
    ControlJob *job = control_jobs + running;
    u64 top = STACK_AT(running) + StackSize;
    unsigned used = arm ? 0 : job->active == 1 ? 40 : 32;
    if (!job->active || nesting || in_callback || reg[arm ? 31 : 4] != top - used)
        fail("invalid console handler frame", running);
    if (job->active == 2 && (u32)reg[0]) {
        job->active = 0;
        end_thread(0);
        return;
    }
    if (!job->count) {
        job->active = 0;
        exit_process(0xc000013au);
        return;
    }
    job->active = 2;
    u64 target = job->handlers[--job->count];
    access_at(target, arm ? 4 : 1, X);
    setup_call(target, job->signal, 0, CTRL_GATE);
}

// Guest-side SERVICE_TABLE_ENTRY dispatcher. Resolve the table once by
// service name. The launcher order, table order and start order may differ.
typedef struct {
    u64 entry, handler, context;
    unsigned thread, stopped, basic;
} ServiceThread;
static ServiceThread service_threads[SharedServices];
static void check_shared_threads(void) {
    for (unsigned i = 0; i < service_group.count; i++) {
        ServiceThread *s = &service_threads[i];
        if (s->thread && !s->stopped && threads[s->thread].state == Terminated)
            fail("shared ServiceMain exited without stopped status", i);
    }
}
static u32 shared_start(unsigned slot, const Message *name) {
    if (slot >= service_group.count)
        return 1083;
    ServiceThread *s = service_threads + slot;
    if (!s->entry || s->thread)
        return 1056;
    u64 args[] = {0, 0, s->entry, name->view, 0, 0};
    u64 handle = create_thread(args);
    if (!handle)
        return last_error;
    unsigned index = (handle - ThreadHandle) / 4;
    close_thread(handle);
    service_arguments(index, name, dispatcher.wide);
    s->thread = index;
    return 0;
}
static u64 shared_dispatcher(u64 table, int wide) {
    if (!table)
        return error(13);
    unsigned count = service_group.count;
    unsigned first = first_host_service();
    if (split_network) {
        if (process_id == guest_pid(1))
            first = InstallerPort;
        else if (process_id == guest_pid(peer_slot()))
            count = NetworkPorts;
        else
            return error(1063);
    }
    if (first >= count)
        return error(1083);
    unsigned length = count - first;
    u64 entries[SharedServices] = {0};
    for (unsigned n = 0; n < length; n++) {
        u64 name = load(table + n * 16, 8), entry = load(table + n * 16 + 8, 8);
        if (!name || !entry)
            return error(1083);
        Message arg = {.op = ScRegister};
        if (!sc_text(&arg, name, wide))
            return 0;
        Name label = {0};
        if (!parse_name(&label, &arg, 0))
            return error(123);
        unsigned i = group_index(&label);
        if (i < first || i >= count || entries[i])
            return error(1083);
        access_at(entry, arm ? 4 : 1, X);
        entries[i] = entry;
    }
    if (load(table + length * 16, 8) || load(table + length * 16 + 8, 8))
        return error(13);
    Message select = {.op = ScName, .a = first, .view = 1, .n = ScVectorBytes};
    if (!rpc(&select) || select.b != service_group.count || select.c < first || select.c >= count)
        return error(1063);
    for (unsigned i = 0; i < count; i++)
        service_threads[i].entry = entries[i];
    dispatcher.wide = wide;
    u32 code = shared_start(select.c, &select);
    if (code)
        return error(code);
    Message start = {.op = ScDispatch};
    if (!rpc(&start))
        fail("shared dispatcher connection", last_error);
    dispatcher.active = 1;
    block_until(CONTROL_WAIT, 0, 0xffffffffu);
    return 1;
}
static void shared_command(void) {
    if (service_command == 0xffffffffu) {
        for (unsigned i = 0; i < service_group.count; i++) {
            unsigned thread = service_threads[i].thread;
            if (thread && threads[thread].state != Terminated) {
                block_until(0, thread, 0xffffffffu);
                return;
            }
        }
        pc = dispatcher.return_pc;
        reg[0] = 1;
        service_command = dispatcher.active = 0;
        return;
    }
    unsigned slot = service_command >> 8;
    unsigned opcode = service_command & 255;
    if (slot >= service_group.count)
        fail("shared service index", slot);
    ServiceThread *s = service_threads + slot;
    u32 result;
    if (opcode == StartEntry) {
        Message name = {.op = ScName, .a = slot, .view = 1, .n = ScVectorBytes};
        if (!rpc(&name))
            result = last_error;
        else if (name.c != slot || name.b != service_group.count)
            fail("shared start selection", slot);
        else
            result = shared_start(slot, &name);
    } else {
        if (!s->handler || (opcode != 1 && opcode != 4))
            fail("shared service command", service_command);
        result = service_invoke(s->handler, s->basic, opcode, s->context);
    }
    service_command = 0;
    Message reply = {.op = ScAcknowledge, .a = result, .b = slot};
    if (!rpc(&reply))
        fail("shared service acknowledgement", last_error);
    block_until(CONTROL_WAIT, 0, 0xffffffffu);
}

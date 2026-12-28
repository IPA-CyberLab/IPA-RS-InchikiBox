// Invoke a guest COM method only after checking the object, table and
// guest code location. No host function pointer is read from guest memory.
static u64 interface_method(u64 object, unsigned slot) {
    u64 table = load(object, 8);
    if (table > ~0ul - 8ul * slot)
        fail("COM method table", table);
    u64 proc = load(table + 8ul * slot, 8);
    if (arm && (proc & 3))
        fail("COM method alignment", proc);
    access_at(proc, arm ? 4 : 1, X);
    return proc;
}
static u32 unknown_service(const u64 *a) {
    if (!a[0] || !a[1] || !a[2] || !a[3])
        return 0x80004003u; // E_POINTER
    access_at(a[1], 16, R);
    access_at(a[2], 16, R);
    save(a[3], 8, 0);
    // Keep the IID and QueryInterface out parameter on the interrupted
    // guest thread's stack, above nested callback frames.
    u64 *sp = reg + (arm ? 31 : 4), top = *sp;
    if (top < STACK_AT(running) + 1024 || top > STACK_AT(running) + StackSize)
        return 0x800703e9u;
    u64 temp = *sp = (top - 32) & ~15ul;
    save(temp, 8, 0x11ce74366d5140c1ul); // IID_IServiceProvider
    save(temp + 8, 8, 0xfa096000aa003480ul);
    save(temp + 16, 8, 0);
    u32 status = call_guest4(interface_method(a[0], 0), a[0], temp, temp + 16, 0);
    u64 provider = load(temp + 16, 8);
    *sp = top;
    // Both reference systems return E_NOTIMPL when QI reports E_NOINTERFACE.
    if (status == 0x80004002u)
        return 0x80004001u;
    if ((int)status < 0 || !provider)
        return 0x80004005u; // E_FAIL
    status = call_guest4(interface_method(provider, 3), provider, a[1], a[2], a[3]);
    call_guest4(interface_method(provider, 2), provider, 0, 0, 0);
    return status;
}

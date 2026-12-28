// Apartment identity belongs to the Windows thread. Never initialize COM
// in a host thread or treat the interpreter's execution thread as the STA.
enum { ComSta = 0, ComMta = 1, ComMain = 3, ComImplicit = 1 };
static int com_present(unsigned kind) {
    for (unsigned i = 0; i < thread_count; i++) {
        const GuestThread *t = threads + i;
        if (t->state != Terminated && t->com_depth && t->com_apartment == kind)
            return 1;
    }
    return 0;
}
static int com_apartment(u32 *kind, u32 *qualifier) {
    const GuestThread *t = &threads[running];
    if (t->com_depth) {
        *kind = t->com_apartment;
        *qualifier = 0;
        return 1;
    }
    if (com_present(ComMta)) {
        *kind = ComMta;
        *qualifier = ComImplicit;
        return 1;
    }
    return 0;
}
static u32 apartment_api(unsigned id, const u64 *a) {
    GuestThread *t = threads + running;
    if (id == ApiCoGetApartmentType) {
        if (!a[0] || !a[1])
            return 0x80070057;
        u32 kind, qualifier;
        if (!com_apartment(&kind, &qualifier))
            return 0x800401f0;
        access_at(a[0], 4, W);
        access_at(a[1], 4, W);
        save(a[0], 4, kind);
        save(a[1], 4, qualifier);
        return 0;
    }
    if (id == ApiCoUninitialize) {
        if (t->com_depth && !--t->com_depth)
            t->com_apartment = 0;
        return 0;
    }
    if (id != ApiCoInitialize && id != ApiCoInitializeEx)
        fail("COM apartment operation", id);
    u32 flags = id == ApiCoInitialize ? 2 : a[1];
    if (a[0] || (flags & ~14u))
        return 0x80070057;
    if (t->com_depth) {
        if ((t->com_apartment != ComMta) != !!(flags & 2))
            return 0x80010106;
        if (t->com_depth == ~0u)
            return 0x8007000e;
        t->com_depth++;
        return 1;
    }
    t->com_apartment = !(flags & 2) ? ComMta : com_present(ComMain) ? ComSta : ComMain;
    t->com_depth = 1;
    return 0;
}

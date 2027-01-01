// Use the same local SCM and ACL checks as OpenService. Hold the
// service handle across the query even if a name is changed concurrently.
static u32 named_service_dacl(Message *m, u64 name, int wide) {
    *m = (Message){.op = ScOpen, .a = ScReadControl};
    if (!sc_text(m, name, wide))
        return last_error;
    m->b = m->n;
    Message temp = {.op = ScManager, .a = 1};
    u64 manager = rpc(&temp);
    if (!manager)
        return temp.error;
    m->value = manager;
    u64 service = rpc(m);
    u32 status = service ? 0 : m->error;
    temp = (Message){.op = ScClose, .value = manager};
    if (!rpc(&temp))
        fail("close temporary service manager", temp.error);
    if (service) {
        status = query_service_dacl(m, service, ScMaxDescriptor);
        temp = (Message){.op = ScClose, .value = service};
        if (!rpc(&temp))
            fail("close temporary service", temp.error);
    }
    return status;
}
// Advapi32 returns a Win32 status directly. A single LocalFree allocation
// owns the descriptor and every pointer returned alongside it.
static u64 file_security_api(unsigned id, const u64 *a) {
    int wide = id != ApiGetNamedSecurityInfoA;
    int named = !wide || id == ApiGetNamedSecurityInfoW || id == ApiSetNamedSecurityInfoW;
    int set = id == ApiSetNamedSecurityInfoW || id == ApiSetSecurityInfo;
    int service = (u32)a[1] == 2; // SE_SERVICE
    if (service ? set : (u32)a[1] != 1)
        return 50;
    if (!a[0])
        return named ? 87 : 6;
    Message m = {.op = FileProtection, .a = (u32)a[2], .c = set};
    if (service) {
        u32 status = service_read_info(m.a);
        if (status)
            return status;
    } else if (named) {
        ResolvedPath path;
        if (!resolve_path(a[0], wide, 0, &path))
            return last_error;
        if (!path.relative.ch[0] || path.trailing)
            return 50;
        put_path(&m, &path.relative);
        m.b = m.n;
    } else {
        m.value = a[0];
    }
    if (set) {
        if ((m.a & ~0x80000000u) != 4)
            return 50;
        if (a[3] || a[4] || a[6])
            return 87;
        if (a[5]) {
            GuestAcl acl;
            u32 status = acl_read(a[5], &acl);
            if (status)
                return status;
            if (acl.used > FileAclBytes || acl.used > sizeof m.data - m.n)
                return 50;
            // Unused ACL capacity can hold caller-private bytes.
            memcpy(m.data + m.n, access_at(a[5], acl.used, R), acl.used);
            encode(m.data + m.n + 2, 2, acl.used);
            m.n += acl.used;
        }
        return rpc(&m);
    }
    if (!a[7])
        return 87;
    for (unsigned i = 3; i <= 7; i++) {
        if (!a[i])
            continue;
        access_at(a[i], 8, W);
        for (unsigned j = 3; j < i; j++)
            if (a[j] && security_overlap(a[i], 8, a[j], 8))
                return 87;
    }
    save(a[7], 8, 0);
    u32 status = !service ? rpc(&m)
                 : named  ? named_service_dacl(&m, a[0], wide)
                          : query_service_dacl(&m, a[0], ScMaxDescriptor);
    if (status)
        return status;
    if (m.n < SdRelative || m.n > sizeof m.data)
        fail("invalid security descriptor reply", m.n);
    if (!sid_allocate(m.data, m.n, a[7], LocalFixed))
        return last_error;
    u64 base = load(a[7], 8);
    static const unsigned offsets[] = {4, 8, 16, 12};
    for (unsigned i = 0; i < 4; i++)
        if (a[3 + i]) {
            unsigned offset = decode(m.data + offsets[i], 4);
            save(a[3 + i], 8, offset ? base + offset : 0);
        }
    return 0;
}

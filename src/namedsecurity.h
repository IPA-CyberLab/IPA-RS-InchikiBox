// Advapi32 returns a Win32 status directly. A single LocalFree allocation
// owns the descriptor and every pointer returned alongside it.
static u64 file_security_api(unsigned id, const u64 *a) {
    int named = id == ApiGetNamedSecurityInfoW || id == ApiSetNamedSecurityInfoW;
    int set = id == ApiSetNamedSecurityInfoW || id == ApiSetSecurityInfo;
    if ((u32)a[1] != 1)
        return 50; // SE_FILE_OBJECT
    if (!a[0])
        return named ? 87 : 6;
    Message m = {.op = FileProtection, .a = (u32)a[2], .c = set};
    if (named) {
        ResolvedPath path;
        if (!resolve_path(a[0], 1, 0, &path))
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
    u32 status = rpc(&m);
    if (status)
        return status;
    if (m.n < SdRelative || m.n > sizeof m.data)
        fail("invalid file descriptor reply", m.n);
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

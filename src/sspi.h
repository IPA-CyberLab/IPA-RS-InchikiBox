// Package discovery is independent of authentication. These Win64
// descriptors are reference metadata. They confer no identity or rights.
static const struct {
    const char *name;
    u32 rpc, maximum, flags;
} security_packages[] = {{"Negotiate", 9, 48256, 8928179},
                         {"NTLM", 10, 2888, 42478391},
                         {"Kerberos", 16, 48000, 42941375}};
enum { PackageCount = sizeof security_packages / sizeof security_packages[0] };
static unsigned find_security_package(u64 addr, unsigned width) {
    for (unsigned i = 0; i < PackageCount; ++i) {
        const char *name = security_packages[i].name;
        for (unsigned j = 0;; ++j) {
            unsigned c = load(addr + j * width, width);
            if (contract_lower(c) != contract_lower(name[j]))
                break;
            if (!c)
                return i;
        }
    }
    return PackageCount;
}
static u32 sspi_api(unsigned id, const u64 *a) {
    if (id == ApiFreeContextBuffer) {
        Block *b = by_handle(a[0]);
        if (!b || b->kind != SspiAllocation)
            return 0x80090301; // SEC_E_INVALID_HANDLE
        discard(b);
        return 0;
    }
    int acquire = id == ApiAcquireCredentialsHandleA || id == ApiAcquireCredentialsHandleW;
    int list = id == ApiEnumerateSecurityPackagesA || id == ApiEnumerateSecurityPackagesW;
    unsigned width = id == ApiQuerySecurityPackageInfoW || id == ApiEnumerateSecurityPackagesW ||
                     id == ApiAcquireCredentialsHandleW ? 2 : 1;
    if ((!acquire && !a[0]) || !a[1])
        return 0x8009035d; // SEC_E_INVALID_PARAMETER
    unsigned first = list ? 0 : find_security_package(a[acquire ? 1 : 0], width);
    if (first == PackageCount)
        return 0x80090305; // SEC_E_SECPKG_NOT_FOUND
    // No provider backend. Never inspect credentials, create a handle,
    // or report successful negotiation from discovery data.
    if (acquire)
        return 0x80090302; // SEC_E_UNSUPPORTED_FUNCTION
    if (list)
        access_at(a[0], 4, W);
    access_at(a[1], 8, W);
    unsigned count = list ? PackageCount : 1;
    static const char comment[] = "InchikiBox package metadata";
    unsigned size = count * (32 + width * (1 + sizeof comment));
    for (unsigned i = 0; i < count; ++i)
        for (const char *p = security_packages[first + i].name; *p; ++p)
            size += width;
    Block *b = allocate(size, SspiAllocation);
    if (!b)
        return 0x80090300; // SEC_E_INSUFFICIENT_MEMORY
    u8 *out = pool + b->offset;
    unsigned cursor = count * 32;
    for (unsigned i = 0; i < count; ++i) {
        unsigned k = first + i;
        u8 *p = out + i * 32;
        encode(p, 4, security_packages[k].flags);
        encode(p + 4, 2, 1);
        encode(p + 6, 2, security_packages[k].rpc);
        encode(p + 8, 4, security_packages[k].maximum);
        for (unsigned field = 0; field < 2; ++field) {
            const char *s = field ? comment : security_packages[k].name;
            encode(p + 16 + field * 8, 8, b->handle + cursor);
            while (*s) {
                encode(out + cursor, width, *s++);
                cursor += width;
            }
            cursor += width; // allocate() already cleared the terminator.
        }
    }
    if (list)
        save(a[0], 4, count);
    save(a[1], 8, b->handle);
    return 0;
}

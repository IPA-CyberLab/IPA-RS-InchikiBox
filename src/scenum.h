// ENUM_SERVICE_STATUS and ENUM_SERVICE_STATUS_PROCESS use two 64-bit
// pointers and a 28/36-byte status followed by four bytes of padding on
// both Windows ABIs. Marshal only whole entries and their two strings.
static unsigned sc_enum_string(const u8 *input, int wide, u8 *out) {
    unsigned n = 0;
    while (n < NameUnits && little16(input + 2 * n))
        ++n;
    if (!n || n == NameUnits)
        fail("invalid enumerated service name", n);
    unsigned bytes = (n + 1) * 2;
    if (!wide)
        return ansi_bytes(input, bytes, out);
    if (out)
        memcpy(out, input, bytes);
    return bytes;
}
static u64 sc_enum_api(unsigned id, const u64 *a) {
    int ex = id == ApiEnumServicesStatusExW || id == ApiEnumServicesStatusExA;
    int dependents = id == ApiEnumDependentServicesW || id == ApiEnumDependentServicesA;
    int wide = id == ApiEnumServicesStatusW || id == ApiEnumServicesStatusExW ||
               id == ApiEnumDependentServicesW;
    if (ex && (u32)a[1])
        return error(124);
    const u64 *p = dependents ? a : a + 1 + ex;
    u64 dest = p[2], needed = p[4], returned = p[5], resume = dependents ? 0 : p[6];
    unsigned capacity = p[3];
    if ((!dest && capacity) || !needed || !returned)
        return error(87);
    access_at(needed, 4, W);
    access_at(returned, 4, W);
    Message m = {.op = ScEnumerate,
                 .value = a[0],
                 .a = dependents ? 0 : p[0],
                 .b = p[1],
                 .view = dependents ? ScDependentView : 0};
    if (resume) {
        access_at(resume, 4, W);
        m.c = load(resume, 4);
    }
    if (ex && p[7]) {
        u64 group = p[7];
        unsigned length;
        u8 name[512];
        if (!guest_text(&group, wide, name, sizeof name, &length))
            return 0;
        m.view = !!length;
    }
    if (!rpc(&m))
        return 0;
    if (m.n > ScEnumBytes * ScEnumLimit || m.n % ScEnumBytes)
        fail("service list size", m.n);
    unsigned count = m.n / ScEnumBytes, stride = ex ? 56 : 48;
    unsigned total = 0, written = 0, fit = 0;
    for (unsigned i = 0; i < count; ++i) {
        const u8 *row = m.data + i * ScEnumBytes;
        total += stride + sc_enum_string(row + 40, wide, 0) +
                 sc_enum_string(row + 40 + 2 * NameUnits, wide, 0);
        if (total <= capacity) {
            written = total;
            fit++;
        }
    }
    if (fit) {
        u8 *base = access_at(dest, written, W);
        unsigned tail = fit * stride;
        for (unsigned i = 0; i < fit; ++i) {
            const u8 *row = m.data + i * ScEnumBytes;
            u8 *record = base + i * stride;
            for (unsigned j = 0; j < 2; j++) {
                encode(record + 8 * j, 8, dest + tail);
                tail += sc_enum_string(row + 40 + j * 2 * NameUnits, wide, base + tail);
            }
            memcpy(record + 16, row + 4, stride - 20);
            encode(record + stride - 4, 4, 0);
        }
        if (tail != written)
            fail("service list conversion", tail);
    }
    if (!dependents || fit != count)
        save(needed, 4, total - written);
    save(returned, 4, fit);
    if (resume)
        save(resume, 4, fit == count ? 0 : decode(m.data + fit * ScEnumBytes, 4));
    return fit == count ? 1 : error(234);
}

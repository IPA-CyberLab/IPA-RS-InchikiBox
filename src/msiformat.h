// With no installation handle only numeric record references are expanded.
static u32 msi_render(MsiSession *session, const MsiObject *o, unsigned *length) {
    const MsiCell *format = msi_cell(o->token, 0);
    if (!format || !format->length)
        return 50;
    const u16 *s = msi.pool + format->offset;
    unsigned n = 0;
    for (unsigned i = 0; i < format->length;) {
        if (s[i] == '[' && i + 1 < format->length && s[i + 1] >= '0' && s[i + 1] <= '9') {
            unsigned j = i + 1, field = 0;
            while (j < format->length && s[j] >= '0' && s[j] <= '9') {
                if (field <= 65535)
                    field = 10 * field + s[j] - '0';
                j++;
            }
            if (j < format->length && s[j] == ']' && field) {
                unsigned len =
                    msi_text(msi_cell(o->token, field), msi.scratch + n, MsiStringMax - n);
                if (len > MsiStringMax - n)
                    return 8;
                n += len;
                i = j + 1;
                continue;
            }
        }
        if (session && s[i] == '[') {
            unsigned j = i + 1;
            while (j < format->length && s[j] != ']')
                j++;
            if (j == format->length)
                return 50;
            MsiText key = {s + i + 1, j - i - 1};
            if (!msi_name(key))
                return 50;
            MsiText value = msi_get(session, key);
            if (value.n > MsiStringMax - n)
                return 8;
            if (value.n)
                memcpy(msi.scratch + n, value.s, value.n * 2);
            n += value.n;
            i = j + 1;
            continue;
        }
        if (n == MsiStringMax)
            return 8;
        msi.scratch[n++] = s[i++];
    }
    *length = n;
    return 0;
}
static u32 msi_format(MsiSession *session, const MsiObject *o, int wide, u64 dest, u64 size) {
    unsigned n;
    u32 status = msi_render(session, o, &n);
    return status ? status : msi_copy_text(msi.scratch, n, wide, dest, size);
}

// Intel SDM Vol 2A, tables 3-48/49. The x87 tag bits refer to physical
// registers, while the eight slots in the image start at logical ST(0).
// Windows x64 CONTEXT uses the 32-bit pointer layout. Guest IP/data
// offsets are metadata only, never host addresses.
static int valid_x87_control(u16 cw) {
    return (cw & 0xe0ff) == 0x7f && (cw & 0x300) != 0x100;
}
static void save_fx_header(u8 *p, const FloatState *s, int wide) {
    for (unsigned i = 0; i < 160; ++i)
        p[i] = 0;
    encode(p, 2, s->control);
    encode(p + 2, 2, s->status);
    p[4] = s->occupied;
    encode(p + 6, 2, s->opcode);
    encode(p + 8, wide ? 8 : 4, s->ip);
    encode(p + 16, wide ? 8 : 4, s->data);
    encode(p + 24, 4, s->mxcsr);
    encode(p + 28, 4, 0xffff);
    for (unsigned i = 0; i < 8; i++) {
        unsigned index = ((s->status >> 11) + i) & 7;
        for (unsigned j = 0; j < 10; j++)
            p[32 + 16 * i + j] = s->st[index][j];
    }
}
static int restore_fx_header(FloatState *s, const u8 *p, int wide) {
    u32 mx = decode(p + 24, 4);
    u16 control = decode(p, 2), status = decode(p + 2, 2);
    // No pending unmasked exceptions. The guest's MXCSR_MASK is
    // informational and cannot authorize extra control bits.
    if (!valid_mxcsr(mx) || !valid_x87_control(control) || (status & 0x8080))
        return 0;
    s->mxcsr = mx;
    s->control = control;
    s->status = status;
    s->occupied = p[4];
    s->opcode = decode(p + 6, 2) & 0x7ff;
    s->ip = decode(p + 8, wide ? 8 : 4);
    s->data = decode(p + 16, wide ? 8 : 4);
    for (unsigned i = 0; i < 8; i++) {
        unsigned index = ((status >> 11) + i) & 7;
        for (unsigned j = 0; j < 10; j++)
            s->st[index][j] = p[32 + 16 * i + j];
    }
    return 1;
}

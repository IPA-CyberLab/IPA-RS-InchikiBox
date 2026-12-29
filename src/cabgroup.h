// Only the command crosses a pipe. Input and output have separate, fixed
// mappings. The installer always uses its private copy of the lengths.
#include "cabinet.h"
enum { ZipGroup = 8, ZipBlockLimit = 65535 };
typedef struct {
    u32 count;
    u16 encoded[ZipGroup], plain[ZipGroup];
} ZipCommand;
typedef struct {
    u8 bytes[ZipGroup][ZipInput];
} ZipPackets;
typedef struct {
    u8 bytes[ZipGroup][ZipWindow];
} ZipOutput;
typedef struct {
    ZipState history;
    unsigned blocks, consumed, produced;
    u8 packet[ZipInput];
} ZipDecoder;
_Static_assert(ZipInput < 65536 && ZipWindow < 65536, "CFDATA length fields");
// The command has already been copied into private memory. Check the
// entire set before decoding the first block. A failure is terminal for
// the dictionary. No partially filled output is acknowledged.
static int zip_decode_group(ZipDecoder *d, const ZipCommand *cmd, const ZipPackets *input,
                            ZipOutput *out, unsigned limit) {
    if (!cmd->count || cmd->count > ZipGroup || d->blocks > ZipBlockLimit - cmd->count ||
        d->consumed > limit || d->produced > CabLimit)
        return 0;
    unsigned consumed = d->consumed, produced = d->produced;
    for (unsigned i = 0; i < cmd->count; ++i) {
        unsigned n = cmd->encoded[i], raw = cmd->plain[i];
        if (!n || n > ZipInput || !raw || raw > ZipWindow ||
            n > limit - consumed || raw > CabLimit - produced)
            return 0;
        consumed += n;
        produced += raw;
    }
    for (unsigned i = 0; i < cmd->count; ++i) {
        unsigned n = cmd->encoded[i];
        memcpy(d->packet, input->bytes[i], n);
        if (!mszip(&d->history, d->packet, n, out->bytes[i], cmd->plain[i]))
            return 0;
    }
    d->blocks += cmd->count;
    d->produced = produced;
    d->consumed = consumed;
    return 1;
}
typedef int (*ZipSubmit)(const ZipCommand *);
static u32 cab_grouped(Cabinet *c, CabStore store, void *dest, ZipPackets *input,
                       const ZipOutput *out, ZipSubmit submit) {
    if (!store || !c->read || c->block || !c->blocks || c->compression != 1 || !input ||
        !out || !submit)
        return CabBad;
    unsigned written = 0;
    while (c->block < c->blocks) {
        ZipCommand cmd = {0};
        unsigned next = written;
        while (cmd.count < ZipGroup && c->block < c->blocks) {
            unsigned n, raw;
            u32 err = cab_packet(c, next, input->bytes[cmd.count], ZipInput, &n, &raw);
            if (err)
                return err;
            cmd.encoded[cmd.count] = n;
            cmd.plain[cmd.count++] = raw;
            next += raw;
        }
        if (!submit(&cmd))
            return CabBad;
        for (unsigned i = 0; i < cmd.count; ++i) {
            u32 err = store(dest, written, out->bytes[i], cmd.plain[i]);
            if (err)
                return err;
            written += cmd.plain[i];
        }
    }
    return written == c->unpacked && c->position == c->size ? 0 : CabBad;
}

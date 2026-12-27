#pragma once
// Bound all variable-length UI reads by the resource record or by
// a caller-supplied limit and the guest's readable pages.
typedef struct {
    const u8 *data;
    u64 base;
    u32 pos, length;
    int extended;
} UiStream;
static int template_value(UiStream *s, unsigned bytes, u32 *value) {
    if (s->pos > s->length || bytes > s->length - s->pos)
        return error(13);
    const u8 *p =
        s->data ? s->data + s->pos : resolve_address(s->base + s->pos, bytes, R, OptionalRead);
    if (!p)
        return error(998);
    *value = decode(p, bytes);
    s->pos += bytes;
    return 1;
}

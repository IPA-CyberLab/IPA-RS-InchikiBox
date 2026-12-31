#pragma once
#include "cabinet.h"

// Installation has a smaller member limit than read-only CAB inspection.
// Retain one bounded, private range per source, even for many destinations.
enum { CabSelectedFiles = 16 };
typedef struct {
    unsigned start, size, captured;
} CabCopy;
typedef struct {
    u8 *data;
    unsigned capacity, used;
    CabCopy files[CabSelectedFiles];
} CabCopies;
static int cab_reserve_copy(CabCopies *c, unsigned index, unsigned size) {
    if (!c->data || index >= CabSelectedFiles || !size || c->used > c->capacity)
        return 0;
    CabCopy *f = c->files + index;
    if (f->size)
        return f->size == size;
    if (size > c->capacity - c->used)
        return 0;
    f->start = c->used;
    f->size = size;
    c->used += size;
    return 1;
}
static int cab_copy_span(const CabCopies *c, const CabCopy *f) {
    return c->data && c->used <= c->capacity && f->start <= c->used &&
           f->size <= c->used - f->start;
}
static const u8 *cab_copy_bytes(const CabCopies *c, unsigned index, unsigned size) {
    if (!size || index >= CabSelectedFiles)
        return 0;
    const CabCopy *f = c->files + index;
    if (f->size != size || f->captured != size || !cab_copy_span(c, f))
        return 0;
    return c->data + f->start;
}

// A block can overlap several selected and unselected members. Keep the
// input cursor in the unpacked folder, the output cursor in the compact
// payload, and each copy's cursor relative to the start of that file.
typedef struct {
    const Cabinet *folder;
    CabStore store;
    void *dest;
    CabCopies *copies;
    unsigned mask, read, written, member;
} CabSelection;
static u32 cab_selection_block(void *arg, unsigned offset, const u8 *data, unsigned n) {
    CabSelection *s = arg;
    const Cabinet *c = s->folder;
    if (c->count > CabSelectedFiles || offset != s->read || offset > c->unpacked ||
        n > c->unpacked - offset)
        return CabBad;
    while (n) {
        if (s->member >= c->count)
            return CabBad;
        const CabMember *member = c->members + s->member;
        if (s->read < member->offset || s->read - member->offset > member->length)
            return CabBad;
        unsigned pos = s->read - member->offset;
        if (pos == member->length) {
            s->member++;
            continue;
        }
        unsigned left = member->length - pos;
        unsigned take = n < left ? n : left;
        if (s->mask & (1u << s->member)) {
            CabCopy *f = s->copies ? s->copies->files + s->member : 0;
            if (f && f->size &&
                (f->size != member->length || f->captured != pos || !cab_copy_span(s->copies, f)))
                return CabBad;
            u32 status = s->store(s->dest, s->written, data, take);
            if (status)
                return status;
            if (f && f->size) {
                memcpy(s->copies->data + f->start + pos, data, take);
                f->captured += take;
            }
            s->written += take;
        }
        s->read += take;
        data += take;
        n -= take;
    }
    return 0;
}

#include "objectname.h"
_Static_assert((unsigned)ViewPage == Page, "guest page size");
static u64 map_section(Message *m, u64 preferred) {
    if (preferred) {
        u64 off = preferred - VIEW_BASE;
        if (off >= VIEW_SPAN || off % ViewStep)
            return error(487);
        m->c = off / ViewStep + 1;
    }
    u64 slot = rpc(m);
    if (!slot)
        return 0;
    if (slot > ViewCount || mappings[slot - 1].length || !m->a || m->a > ViewStep ||
        (m->b != R && m->b != (R | W)) ||
        (preferred && slot != (preferred - VIEW_BASE) / ViewStep + 1))
        fail("invalid mapped view", slot);
    mappings[slot - 1] = (GuestView){m->a, m->b};
    return VIEW_BASE + (slot - 1) * ViewStep;
}
static u64 section_api(unsigned id, const u64 *a) {
    Message m = {0};
    if (id == ApiCreateFileMappingW || id == ApiCreateFileMappingA) {
        if (!a[0])
            return error(6);
        m.value = a[0] == ~0ul ? 0 : a[0];
        if (!default_security(a[1], &m.inherit))
            return 0;
        if ((u32)a[3] || (u32)a[4] > (m.value ? VolumeBytes : ViewStep))
            return error(8);
        m.op = CreateSection;
        m.a = (u32)a[2] & ~0x08000000u; // SEC_COMMIT is the default
        m.b = a[4];
        if (!object_argument(&m, a[5], id == ApiCreateFileMappingW))
            return 0;
        return rpc(&m);
    }
    if (id == ApiOpenFileMappingW || id == ApiOpenFileMappingA) {
        m.inherit = !!(u32)a[1];
        if (!a[2])
            return error(87);
        m.op = FindSection;
        m.a = a[0];
        if (!object_argument(&m, a[2], id == ApiOpenFileMappingW))
            return 0;
        return rpc(&m);
    }
    if (id == ApiMapViewOfFile || id == ApiMapViewOfFileEx) {
        if ((u32)a[3] & (ViewStep - 1))
            return error(1132);
        if ((u32)a[2] || (u32)a[3] || a[4] > ViewStep)
            return error(87);
        m.op = MapSection;
        m.value = a[0];
        m.a = a[1];
        m.b = a[4];
        return map_section(&m, id == ApiMapViewOfFileEx ? a[5] : 0);
    }
    if (id == ApiFlushViewOfFile) {
        u64 off = a[0] - VIEW_BASE;
        if (off >= VIEW_SPAN)
            return error(487);
        unsigned start = off % ViewStep, length = mappings[off / ViewStep].length;
        if (start >= length || a[1] > length - start)
            return error(487);
        m.op = FlushSection;
        m.value = off / ViewStep + 1;
        m.a = start;
        m.b = a[1];
        return rpc(&m);
    }
    if (id == ApiUnmapViewOfFile) {
        u64 off = a[0] - VIEW_BASE;
        if (off >= VIEW_SPAN || off % ViewStep || !mappings[off / ViewStep].length)
            return error(487);
        m.op = UnmapSection;
        m.value = off / ViewStep + 1;
        if (!rpc(&m))
            return 0;
        mappings[off / ViewStep] = (GuestView){0};
        exclusive_bytes = 0;
        return 1;
    }
    fail("unknown section API", id);
}

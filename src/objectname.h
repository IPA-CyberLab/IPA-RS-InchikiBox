#pragma once
#include "textarg.h"
// Use the process ANSI code page for A entry points. Local\\ is a
// session selector, never a host path. No host-global namespace exists.
static int object_argument(Message *m, u64 address, int wide) {
    if (!address)
        return 1;
    if (!guest_text(&address, wide, m->data, 2 * (NameUnits + 6), &m->n))
        return 0;
    if (!m->n)
        return error(123);
    unsigned separator = 0;
    for (unsigned i = 0; i < m->n; i += 2)
        if (decode(m->data + i, 2) == '\\') {
            separator = i + 2;
            break;
        }
    if (separator) {
        static const u16 prefix[] = u"Local\\";
        if (separator != sizeof prefix - 2)
            return error(123);
        for (unsigned i = 0; i < separator / 2; i++)
            if (decode(m->data + i * 2, 2) != prefix[i])
                return error(123);
        m->n -= separator;
        if (!m->n)
            return error(123);
        memmove(m->data, m->data + separator, m->n);
    }
    if (m->n >= 2 * NameUnits)
        return error(206);
    return 1;
}

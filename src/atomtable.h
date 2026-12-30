#pragma once
#include "encoding.h"
#include "charcase.h"
// This image starts with an empty table. Each cloned worker owns its
// local copy. Only the session broker processes global atom requests.
enum { AtomFirst = 0xc000, AtomSlots = 64, AtomUnits = 255, AtomBytes = 2 * AtomUnits };
enum { AtomAdd = 1, AtomFind, AtomErase, AtomRead };
typedef struct {
    u32 references;
    u16 units;
    u16 spelling[AtomUnits];
} AtomRecord;
static AtomRecord strings_by_atom[AtomSlots];
static unsigned atom_integer(Message *m, u32 value) {
    if (!value || value >= AtomFirst)
        return 87;
    if (m->a == AtomAdd || m->a == AtomFind)
        m->value = value;
    else if (m->a == AtomRead) {
        unsigned digits = 1;
        for (u32 t = value; t >= 10; t /= 10)
            digits++;
        m->n = 2 * (1 + digits);
        encode(m->data, 2, '#');
        while (digits) {
            encode(m->data + 2 * digits--, 2, '0' + value % 10);
            value /= 10;
        }
        m->value = 1;
    }
    return 0;
}
static unsigned atom_string(Message *m, unsigned bytes, AtomRecord *table, int permanent) {
    if (!bytes || (bytes & 1) || bytes > AtomBytes || m->b)
        return 87;
    u16 spelling[AtomUnits], folded[AtomUnits];
    unsigned length = bytes / 2;
    int numeric = !permanent && length > 1;
    for (unsigned i = 0; i < length; i++) {
        u16 c = spelling[i] = decode(m->data + i * 2, 2);
        if (!c)
            return 87;
        if (!i ? c != '#' : (c < '0' || c > '9'))
            numeric = 0;
        int upper = nls_case(c, 0);
        if (upper < 0)
            return 50;
        folded[i] = upper;
    }
    if (numeric) {
        u32 id = 0;
        for (unsigned i = 1; i < length; i++) {
            id = 10 * id + spelling[i] - '0';
            if (id >= AtomFirst)
                return 87;
        }
        return atom_integer(m, id);
    }
    unsigned slot = AtomSlots;
    for (unsigned i = 0; i < AtomSlots; i++) {
        AtomRecord *record = table + i;
        if (!record->references) {
            if (slot == AtomSlots)
                slot = i;
            continue;
        }
        if (length != record->units)
            continue;
        unsigned j = 0;
        while (j < length && nls_case(record->spelling[j], 0) == folded[j])
            j++;
        if (j != length)
            continue;
        if (m->a == AtomAdd && !permanent) {
            if (record->references == ~0u)
                return 8;
            record->references++;
        }
        m->value = AtomFirst + i;
        return 0;
    }
    if (m->a == AtomFind)
        return 2;
    if (slot == AtomSlots)
        return 8;
    AtomRecord *record = table + slot;
    record->references = 1;
    record->units = length;
    memcpy(record->spelling, spelling, bytes);
    m->value = AtomFirst + slot;
    return 0;
}
static unsigned named_atom(Message *m, AtomRecord *table, int permanent) {
    unsigned bytes = m->n;
    m->value = m->n = 0;
    if (permanent && !((m->a == AtomAdd && bytes) || (m->a == AtomRead && m->b >= AtomFirst)))
        return 87;
    if (m->c || m->a < AtomAdd || m->a > AtomRead)
        return 87;
    if (m->a == AtomAdd || m->a == AtomFind)
        return bytes ? atom_string(m, bytes, table, permanent) : atom_integer(m, m->b);
    if (bytes)
        return 87;
    if (m->b < AtomFirst)
        return atom_integer(m, m->b);
    unsigned slot = m->b - AtomFirst;
    if (slot >= AtomSlots || !table[slot].references)
        return 6;
    AtomRecord *record = table + slot;
    if (m->a == AtomErase) {
        if (!--record->references)
            memset(record, 0, sizeof *record);
    } else {
        m->n = 2 * record->units;
        for (unsigned i = 0; i < record->units; i++)
            encode(m->data + 2 * i, 2, record->spelling[i]);
        m->value = 1;
    }
    return 0;
}
static unsigned atom_operation(Message *m) {
    return named_atom(m, strings_by_atom, 0);
}

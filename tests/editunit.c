#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/geometry.h"
static _Noreturn void fail(const char *s, u64 x) {
    (void)s;
    (void)x;
    quit(254);
}
#include "../src/editbuffer.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__ % 253 + 1);                                                              \
    } while (0)

static struct {
    u64 guard1;
    EditLine field;
    u64 guard2;
} box;
static EditLine *const line = &box.field;
static const u16 sample[] = {'A', 0xd83d, 0xde00, 0x304b, 0x3099, 0x309a, 0xff11};
static void expect(const u16 *s, unsigned n) {
    EditVersion *v = edit_version(line);
    CHECK(v->length == n && v->value[n] == 0 && line->first <= line->last && line->last <= n);
    CHECK(line->origin <= n && line->anchor <= n && line->caret <= n);
    for (unsigned i = 0; i < n; i++)
        CHECK(v->value[i] == s[i]);
}
static void select_units(void) {
    edit_initialize(line, EPassword);
    CHECK(line->password == '*' && line->limit == EditDefaultLimit && !line->history);
    edit_write(line, ESet, 0, 0, 0, sample, 7);
    expect(sample, 7);
    CHECK(!line->modified && !edit_selected(line));
    edit_selection(line, 6, 1);
    CHECK(edit_selected(line) == 0x60001);
    edit_selection(line, ~0u, 2);
    CHECK(edit_selected(line) == 0x60006);
    edit_selection(line, 1, ~0u);
    CHECK(edit_selected(line) == 0x70001);
    edit_selection(line, ~1u, ~0u);
    CHECK(edit_selected(line) == 0x70007);
    const EditVersion *v = edit_version(line);
    for (unsigned i = 0; i < 7;) {
        unsigned next = edit_next(v, i);
        CHECK(next > i && next <= 7 && edit_previous(v, next) == i);
        i = next;
    }
    CHECK(edit_next(v, 1) == 3 && edit_next(v, 3) == 6 && edit_next(v, 7) == 7);
    // EM_SETSEL accepts a code unit boundary inside a pair.
    edit_selection(line, 1, 2);
    CHECK(line->last == 2 && edit_previous(v, 2) == 1 && edit_next(v, 2) == 3);
    edit_write(line, EReplace, 1, 1, 2, sample, 1);
    CHECK(v->value[1] == 'A' && v->value[2] == 0xde00);
    edit_undo(line);
    expect(sample, 7);
    CHECK(edit_selected(line) == 0x20001);
    edit_initialize(line, 0);
    edit_undo(line);
    expect(0, 0);
    CHECK(!line->password && !line->modified && !line->history);
}
static u16 data[EditCapacity];
static void edges(void) {
    edit_initialize(line, 0);
    line->limit = EditCapacity;
    for (unsigned i = 0; i < EditCapacity; i++) {
        data[i] = (i % 124) + 1;
        edit_write(line, EType, 1, i, i, data + i, 1);
    }
    expect(data, EditCapacity);
    CHECK(edit_selected(line) == 0x7fff7fff);
    edit_undo(line);
    expect(0, 0);
    CHECK(!edit_selected(line));
    edit_undo(line);
    expect(data, EditCapacity);
    CHECK(edit_selected(line) == 0x7fff0000);
    for (unsigned i = EditCapacity; i; i--)
        edit_write(line, EBackspace, 1, i - 1, i, 0, 0);
    expect(0, 0);
    edit_undo(line);
    expect(data, EditCapacity);
    CHECK(edit_selected(line) == 0x7fff0000);
    line->origin = EditCapacity;
    for (unsigned i = 0; i < 128; i++)
        edit_write(line, EDelete, 1, 0, 1, 0, 0);
    expect(data + 128, EditCapacity - 128);
    edit_undo(line);
    expect(data, EditCapacity);
    CHECK(edit_selected(line) == 0x800000);
    edit_forget(line);
    unsigned rev = line->revision;
    edit_undo(line);
    expect(data, EditCapacity);
    CHECK(rev == line->revision);
}
static void clipped_restore(void) {
    edit_initialize(line, 0);
    line->limit = 4;
    edit_write(line, ESet, 0, 0, 0, sample, 7);
    edit_write(line, EReplace, 1, 1, 6, data, 2);
    CHECK(edit_undo(line));
    expect((const u16[]){'A', 0xd83d, 0xde00, 0xff11}, 4);
    CHECK(line->history && edit_selected(line) == 0x40001);
    CHECK(!edit_undo(line));
    expect((const u16[]){'A', 1, 2, 0xff11}, 4);
    line->limit = 1;
    edit_write(line, EClear, 1, 1, 3, 0, 0);
    CHECK(edit_undo(line) && !line->history);
    expect((const u16[]){'A', 0xff11}, 2);
    CHECK(!edit_undo(line));
}
static unsigned state = 914;
static unsigned pick(unsigned n) {
    state = state * 1664525u + 1013904223u;
    return (state >> 8) % n;
}
// Reference replacements do not share the implementation's memmove or
// version bookkeeping. Check both selectable spans after undo and redo.
static void replacements(void) {
    u16 a[256], b[256];
    unsigned n = 0;
    edit_initialize(line, 0);
    for (unsigned iter = 0; iter < 65536; iter++) {
        unsigned i = pick(n + 1), j = i + pick(n - i + 1), m = pick(8);
        if (n - (j - i) + m > 256)
            m = 0;
        unsigned count = 0;
        for (unsigned z = 0; z < i; z++)
            b[count++] = a[z];
        for (unsigned z = 0; z < m; z++)
            b[count++] = sample[z];
        for (unsigned z = j; z < n; z++)
            b[count++] = a[z];
        edit_write(line, EReplace, 1, i, j, sample, m);
        expect(b, count);
        CHECK(line->caret == i + m && line->history && line->modified);
        edit_undo(line);
        expect(a, n);
        CHECK(edit_selected(line) == (i == j ? 0 : (i | j << 16)));
        edit_undo(line);
        expect(b, count);
        CHECK(edit_selected(line) == (!m ? 0 : (i | (i + m) << 16)));
        n = count;
        for (unsigned z = 0; z < n; z++)
            a[z] = b[z];
    }
}
void boot(void) {
    box.guard1 = 0xaabbccdd;
    box.guard2 = 0xbbccddaa;
    select_units();
    edges();
    clipped_restore();
    replacements();
    CHECK(box.guard1 == 0xaabbccdd && box.guard2 == 0xbbccddaa);
    quit(0);
}

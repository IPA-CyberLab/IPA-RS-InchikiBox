#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/geometry.h"
static _Noreturn void fail(const char *s, u64 x) {
    (void)s;
    (void)x;
    quit(254);
}
#include "../src/editbuffer.h"
#include "../src/editrows.h"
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
static void nested_text(void) {
    static ControlStorage storage;
    const u16 *a = edit_hold(&storage, sample, 7);
    memset(storage.work, 0, sizeof storage.work);
    storage.work[0] = 'z';
    const u16 *b = edit_hold(&storage, storage.work, EditCapacity - 7);
    CHECK(a && b && b == a + 7 && storage.held == EditCapacity && b[0] == 'z');
    CHECK(!edit_hold(&storage, sample, 1) && storage.held == EditCapacity);
    storage.held -= EditCapacity - 7;
    CHECK(edit_hold(&storage, sample, 7) == b);
    storage.held -= 7;
    for (unsigned i = 0; i < 7; ++i)
        CHECK(a[i] == sample[i] && b[i] == sample[i]);
    storage.held -= 7;
    CHECK(!storage.held && edit_hold(&storage, 0, 0) == a && !storage.held);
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
static unsigned cluster_width(const EditTabs *tabs, const u16 *s, unsigned count, unsigned x) {
    (void)count;
    (void)tabs;
    return *s == 9 ? 4 - x % 4 : *s < 128 ? 1 : 2;
}
static void rows(void) {
    EditTabs tabs = {0};
    CHECK(edit_tab(&tabs, 1) == 63 && edit_tab(&tabs, 64) == 64);
    tabs = (EditTabs){.count = 1, .stops = {24}};
    CHECK(edit_tab(&tabs, 42) == 6 && edit_tab(&tabs, 48) == 24);
    tabs = (EditTabs){.count = 3, .stops = {24, 40, 104}};
    CHECK(edit_tab(&tabs, 24) == 16 && edit_tab(&tabs, 76) == 28 && edit_tab(&tabs, 104) == 24);
    static EditRows map;
    static const u16 sample[] = {'a', 'b', 13, 10, 'x', 13, 10, 13, 10};
    line->tabs.cell = 39;
    edit_initialize(line, 0);
    CHECK(!line->tabs.cell);
    edit_write(line, ESet, 0, 0, 0, sample, 9);
    EditVersion *v = edit_version(line);
    edit_rows(&map, v, 0, 0, &line->tabs);
    CHECK(map.count == 4 && map.rows[0].end == 2 && map.rows[1].first == 4);
    CHECK(map.rows[1].end == 5 && map.rows[2].first == 7 && map.rows[3].end == 9);
    CHECK(edit_row_number(&map, 3) == 0 && edit_row_number(&map, 4) == 1);
    CHECK(edit_row_number(&map, 8) == 2 && edit_row_number(&map, 9) == 3);
    CHECK(edit_unselected(&map, 1, 4) == 2 && edit_unselected(&map, 1, 5) == 1);
    static const u16 wrap[] = {'a', ' ', 'b', 'c', 'd', ' ', 0xd83d, 0xdca1, 0x3099, 9, 0x6c34};
    edit_write(line, ESet, 0, 0, v->length, wrap, sizeof wrap / sizeof *wrap);
    edit_rows(&map, v, 4, cluster_width, &line->tabs);
    CHECK(map.count == 4 && map.rows[0].end == 2 && map.rows[1].end == 6);
    CHECK(map.rows[2].end == 10 && map.rows[3].first == 10);
    edit_rows(&map, v, 0, cluster_width, &line->tabs);
    CHECK(map.count == 9 && map.rows[6].first == 6 && map.rows[6].end == 9);
    CHECK(v->value[7] == 0xdca1 && v->length == 11);
    static const u16 endings[] = {'a', 10, 'b', 13, 10, 'x', 10};
    edit_write(line, ESet, 0, 0, v->length, endings, 7);
    edit_rows(&map, v, 0, 0, &line->tabs);
    CHECK(map.count == 3 && map.rows[0].end == 3 && map.rows[1].first == 5);
    CHECK(map.rows[1].end == 7 && map.rows[2].first == 7);
    CHECK(edit_unselected(&map, 0, 4) == ~0u);
    // The repeated LF goes in the returned slice, with no synthesized
    // CR CR LF. A TAB may consume the rest of a visual row instead.
    static u16 work[EditCapacity + 1];
    static const u16 controls[] = {'a', 13, 10, 10, 'b', 'c', 9, 'd', 'e'};
    edit_write(line, ESet, 0, 0, v->length, controls, 9);
    edit_rows(&map, v, 3, cluster_width, &line->tabs);
    CHECK(map.count == 3 && map.rows[0].end == 4 && map.rows[1].first == 4);
    CHECK(map.rows[1].end == 7 && map.rows[2].first == 7);
    CHECK(edit_format_lines(line, &map, work));
    CHECK(v->length == 12 && v->value[4] == 'b' && v->value[6] == 9);
    CHECK(v->value[7] == 13 && v->value[8] == 13 && v->value[9] == 10);
    edit_rows(&map, v, 3, cluster_width, &line->tabs);
    CHECK(map.count == 3 && map.rows[1].end == 7 && map.rows[2].first == 10);
    CHECK(edit_format_lines(line, 0, work));
    expect(controls, 9);
    static const u16 hyphens[] = {'a', 'b', 'c', '-', '-', 'a', 'b', 'c', 'd'};
    edit_write(line, ESet, 0, 0, v->length, hyphens, 9);
    edit_rows(&map, v, 4, cluster_width, &line->tabs);
    CHECK(map.count == 3 && map.rows[1].first == 3 && map.rows[1].end == 5);
    // Compare the same marks just inside the margin. The continuation
    // of an overlong run must still make progress on the next row.
    static const u16 marked[][8] = {
        {'a', 'a', '[', '(', 'b', 'b', 'b', 'b'},  {'7', '7', '-', '.', '7', '7', '7', '7'},
        {'a', 'a', '+', 'b', 'b', 'b', 'b', 'b'},  {'1', '1', '+', '2', '2', '2', '2', '2'},
        {'1', '1', '+', '+', '2', '2', '2', '2'},  {'a', 'a', '%', 'x', 'y', 'z', 'z', 'z'},
        {'a', 'a', '\\', 'z', 'x', 'z', 'x', 'z'},
    };
    static const unsigned cuts[] = {2, 2, 2, 5, 3, 2, 2};
    for (unsigned i = 0; i < sizeof marked / sizeof *marked; i++) {
        edit_write(line, ESet, 0, 0, v->length, marked[i], 8);
        edit_rows(&map, v, 5, cluster_width, &line->tabs);
        CHECK(map.rows[0].end == cuts[i] && map.rows[1].first == cuts[i]);
        CHECK(map.rows[map.count - 1].end == 8);
    }
    static const u16 point[] = {'a', 'b', 13, 0xd83d, 0xdca1, 'c', 'd'};
    edit_write(line, ESet, 0, 0, v->length, point, 7);
    edit_rows(&map, v, 3, cluster_width, &line->tabs);
    CHECK(map.count == 2 && map.rows[0].retained && map.rows[0].end == 5 && map.rows[1].first == 5);
    CHECK(edit_format_lines(line, &map, work));
    expect(point, 7);
    // Maximal height with single-unit wrapping and a terminal LF.
    v->length = EditCapacity;
    for (unsigned i = 0; i < EditCapacity; ++i)
        v->value[i] = 10;
    v->value[v->length] = 0;
    edit_rows(&map, v, 1, cluster_width, &line->tabs);
    CHECK(map.count == EditCapacity + 1 && edit_row_number(&map, v->length) == EditCapacity);
    for (unsigned i = 0; i < map.count; ++i)
        CHECK(map.rows[i].first == i && map.rows[i].end == edit_min(i + 1, EditCapacity));
    v->value[EditCapacity - 1] = 13;
    edit_rows(&map, v, 0, 0, &line->tabs);
    CHECK(map.count == 1 && map.rows[0].end == EditCapacity);
    edit_initialize(line, EMulti);
    edit_write(line, ESet, 0, 0, 0, endings, 7);
    edit_write(line, EType, 1, 3, 3, endings, 1);
    CHECK(!edit_undo(line) && line->caret == 3 && line->first == 3);
    CHECK(!edit_undo(line) && line->first == 3 && line->last == 4);
}
static void format_lines(void) {
    static u16 work[EditCapacity + 1];
    static EditRows map;
    const u16 text[] = {'a', 'b', 'c', 'd', 13, 10, 'x'};
    const u16 formatted[] = {'a', 'b', 13, 13, 10, 'c', 'd', 13, 10, 'x'};
    edit_initialize(line, EMulti);
    edit_write(line, ESet, 0, 0, 0, text, 7);
    edit_selection(line, 2, 5);
    EditVersion *v = edit_version(line);
    map = (EditRows){.count = 3, .rows = {{0, 2, 0}, {2, 4, 0}, {6, 7, 0}}};
    CHECK(edit_format_lines(line, &map, work));
    expect(formatted, 10);
    CHECK(line->first == 2 && line->last == 5 && !line->modified && !line->history);
    edit_rows(&map, v, 0, 0, &line->tabs);
    CHECK(map.count == 3 && map.rows[1].first == 5 && edit_row_number(&map, 4) == 0);
    CHECK(edit_format_lines(line, &map, work));
    expect(formatted, 10);
    CHECK(edit_format_lines(line, 0, work));
    expect(text, 7);
    // Undo an insertion after layout has materialized a new break.
    const u16 with_gap[] = {'a', 'b', 13, 13, 10, 'c', 'd', 13, 10, 'x'};
    const u16 insert[] = {'x', 'y'};
    edit_write(line, EReplace, 1, 1, 1, insert, 2);
    edit_rows(&map, v, 4, cluster_width, &line->tabs);
    CHECK(edit_format_lines(line, &map, work) && line->history && v->length == 12);
    CHECK(!edit_undo(line));
    expect(with_gap, 10);
    CHECK(!edit_undo(line) && edit_version(line) == v && v->length == 12);
    CHECK(edit_format_lines(line, 0, work) && v->length == 9);
    CHECK(!edit_undo(line));
    expect(text, 7);
    v = edit_version(line);
    edit_forget(line);
    v->length = EditCapacity;
    for (unsigned i = 0; i < EditCapacity; i++)
        v->value[i] = 'Q';
    v->value[EditCapacity] = 0;
    edit_rows(&map, v, 1, cluster_width, &line->tabs);
    unsigned revision = line->revision;
    CHECK(!edit_format_lines(line, &map, work) && line->revision == revision);
    CHECK(v->length == EditCapacity && v->value[1] == 'Q' && v->value[EditCapacity - 1] == 'Q' &&
          !v->value[EditCapacity]);
}
void boot(void) {
    format_lines();
    box.guard1 = 0xaabbccdd;
    box.guard2 = 0xbbccddaa;
    nested_text();
    select_units();
    edges();
    clipped_restore();
    replacements();
    rows();
    CHECK(box.guard1 == 0xaabbccdd && box.guard2 == 0xbbccddaa);
    quit(0);
}

#include "../../src/shellread.h"
// Verify the actual files after all guest processes have terminated.
static void check_card(const Name *file, const u16 *program, const u16 *title) {
    const MemoryFile *f = find_disk(file);
    ShellLinkValues value;
    CHECK(f && !f->directory && f->length &&
          shell_link_read(&value, f->bytes, f->length) == f->length);
    CHECK(value.raw && value.preferred && value.show == 1 && !value.hotkey && !value.icon_index);
    CHECK(!value.part[LinkArguments].length && !value.part[LinkWorking].length &&
          !value.part[LinkIcon].length);
    const u16 *expected[] = {program, title};
    for (unsigned i = 0; i < 2; i++) {
        const ShellPart *part = &value.part[i ? LinkDescription : LinkPath];
        unsigned j = 0;
        while (expected[i][j]) {
            CHECK(j < part->length && expected[i][j] == part->text[j]);
            ++j;
        }
        CHECK(j == part->length);
    }
}
static void check_launcher(int edited) {
    const Name paper = {u"メモ帳.lnk"}, calc = {u"電卓.lnk"}, month = {u"カレンダー.lnk"};
    check_card(&paper, u"C:\\Inchiki\\Paper.exe", edited ? u"予定メモ" : u"メモ帳");
    check_card(&calc, u"C:\\Inchiki\\Abacus.exe", u"電卓");
    check_card(&month, u"C:\\Inchiki\\Month.exe", u"カレンダー");
}
// Decode the note from the committed broker volume after all PEs have
// exited. No guest UI or CPU interpreter is involved in the comparison.
static void verify_appdesk(const char *path, unsigned kind) {
    static Registry keys;
    registry = &keys;
    state_open(path, 0);
    state_load();
    check_launcher(kind == 10);
    if (kind == 10) {
        CHECK(file_count == 3);
        return;
    }
    CHECK(file_count == 4);
    const Name name = {u"机のメモ.txt"};
    if (!kind) {
        const u16 expected[] = u"\ufeff今日の計算\r\n168\r\n-64\r\n\r\n\r\n";
        note(name, expected, sizeof expected - 2);
        return;
    }
    if (kind == 3 || kind == 4) {
        const u16 east[] = u"\ufeff東の計算\r\n168\r\n\r\n\r\n\r\n";
        const u16 west[] = u"\ufeff西の計算\r\n767\r\n\r\n\r\n\r\n";
        note(name, kind == 3 ? east : west, (kind == 3 ? sizeof east : sizeof west) - 2);
        return;
    }
    if (kind == 8 || kind == 9) {
        // The other session has a different title, clipboard result and last row.
        const u16 east[] = u"\ufeff東の計算\r\n168\r\n"
                           u"\r\n\r\n\r\n\r\n\r\n\r\n\r\n\r\n\r\n\r\n東の最終行\r\n";
        const u16 west[] = u"\ufeff西の計算\r\n767\r\n"
                           u"\r\n\r\n\r\n\r\n\r\n\r\n\r\n\r\n\r\n\r\n西の最終行\r\n";
        note(name, kind == 8 ? east : west, (kind == 8 ? sizeof east : sizeof west) - 2);
        return;
    }
    const MemoryFile *f = find_disk(&name);
    CHECK(f && !f->directory);
    int tall = kind >= 5;
    const u16 *prefix = kind == 1 || kind == 5 || kind == 6 ? u"\ufeff今日の計算\r\n168\r\n"
                                                            : u"\ufeff再開\r\n168\r\n";
    unsigned i = 0;
    while (prefix[i]) {
        CHECK(2 * i + 2 <= f->length && decode(f->bytes + 2 * i, 2) == prefix[i]);
        i++;
    }
    const u16 last[] = u"これは最終行です\r\n";
    unsigned breaks = tall ? 10 : 3;
    unsigned last_units = tall ? sizeof last / 2 - 1 : 0;
    CHECK(f->length == 2 * (i + (kind == 5 ? 0 : 10) + breaks * 2 + last_units));
    u8 date[10];
    for (unsigned j = 0; kind != 5 && j < 10; j++, i++) {
        u16 c = decode(f->bytes + 2 * i, 2);
        CHECK(j == 4 || j == 7 ? c == '/' : c >= '0' && c <= '9');
        date[j] = c;
    }
    for (unsigned j = 0; j < breaks; j++, i += 2)
        CHECK(decode(f->bytes + 2 * i, 4) == 0x000a000d);
    for (unsigned j = 0; j < last_units; j++, i++)
        CHECK(decode(f->bytes + 2 * i, 2) == last[j]);
    if (kind == 5)
        return;
    // The caller checks these ten bytes against an independent clock.
    CHECK(exact(Write, 1, date, sizeof date));
}

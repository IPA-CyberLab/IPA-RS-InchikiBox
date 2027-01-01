#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
static _Noreturn void fail(const char *what, u64 n) {
    say(what);
    hex(n);
    quit(254);
}
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__ % 255 + 1);                                                              \
    } while (0)
static Message at(unsigned owner, unsigned op, const u16 *path) {
    Message m = {.op = op, .a = 3 | ReadMetadata | WriteMetadata, .b = 7, .c = 2};
    while (*path) {
        encode(m.data + m.n, 2, *path++);
        m.n += 2;
    }
    object_request(owner, &m);
    return m;
}
#include "state-layout.h"
#include "nodefields/state.h"
static void handle_cases(void);
static void name_cases(void);
static void directory_cases(void) {
    disk_now = 123456789;
    const u16 *bad[] = {u"..\\other", u"C:\\host",      u"sub\\..\\other", u"sub\\.",
                        u"sub\\\\a",  u"\\share",       u"sub\\a/b",       u".\\file",
                        u"nul.txt",   u"sub\\PRN .txt", u"COM1",           u"x:y",
                        u"pat*"};
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; i++) {
        CHECK(at(0, OpenDisk, bad[i]).error == 123);
        CHECK(at(1, CreateFolder, bad[i]).error == 123);
    }
    CHECK(!file_count && !opens[0] && !opens[1]);
    CHECK(at(0, OpenDisk, u"sub\\test").error == 3);
    CHECK(at(1, CreateFolder, u"Sub").value);
    CHECK(at(0, ChangeFolder, u"SUB").value);
    CHECK(at(1, RemoveFolder, u"sub").error == 32);
    release_all(0);
    CHECK(at(1, RemoveFolder, u"sub").value);
    CHECK(at(0, CreateFolder, u"日本語").value);
    CHECK(at(0, CreateFolder, u"日本語\\書類").value);
    CHECK(at(1, RemoveFolder, u"日本語").error == 145);
    CHECK(at(1, CreateFolder, u"日本語\\書類").error == 183);
    CHECK(at(1, OpenDisk, u"日本語\\書類").error == 5);
    CHECK(at(0, OpenDisk, u"日本語\\書類\\Aa.txt").value == FirstFile);
    CHECK(at(0, CreateFolder, u"日本語\\書類\\aa.TXT").error == 183);
    CHECK(at(1, OpenDisk, u"日本語\\書類\\aa.txt\\not-a-dir").error == 3);
    CHECK(at(1, ScanFolder, u"日本語\\*\\*.txt").error == 123);
    Message m = at(1, ScanFolder, u"日本語\\書類\\*.*");
    CHECK(m.value && m.n == DirectoryRow * 3 + 2 + 4 + 12);
    CHECK(decode(m.data, 4) == 16 && decode(m.data + 2 * DirectoryRow + 6, 4) == 32);
    CHECK(decode(m.data + 2 * DirectoryRow + 10, 8) == disk_now);
    CHECK(at(1, ScanFolder, u"日本語\\書類\\??.TXT").n == DirectoryRow + 12);
    CHECK(at(1, ScanFolder, u"日本語\\書類\\*.xxx").error == 2);
    m = (Message){.op = ReadTimes, .value = FirstFile, .n = 24};
    object_request(1, &m);
    CHECK(!m.value && m.error == 6 && !m.n);
    m = (Message){.op = SetTimes, .value = FirstFile, .n = 24};
    encode(m.data, 8, 44);
    encode(m.data + 8, 8, ~0ul);
    object_request(0, &m);
    CHECK(!m.value && m.error == 50 && files[2].created == disk_now);
    CHECK(!disk_match(u"*.*a?", u"abc") && disk_match(u"*a??*", u"文A字c"));
    handle_cases();
    name_cases();
}
static Message rooted(unsigned owner, u64 root, unsigned mode, const u16 *path) {
    Message m = {
        .op = OpenDisk, .value = root, .a = 3 | ReadMetadata, .b = 7, .c = mode | NativeOpen};
    while (*path) {
        encode(m.data + m.n, 2, *path++);
        m.n += 2;
    }
    object_request(owner, &m);
    return m;
}
static void handle_cases(void) {
    unsigned count = file_count;
    Message m = rooted(0, 0, 3 | AcceptDirectory | RequireDirectory, u"");
    CHECK(m.value != ~0ul);
    u64 root = m.value;
    CHECK(lookup(0, root)->file == &volume_root_file);
    CHECK(rooted(1, root, 1, u"x").error == 6);
    CHECK(rooted(0, root, 1, u"..\\x").error == 123);
    CHECK(rooted(0, root, 1, u"\\x").error == 123);
    CHECK(rooted(0, root, 1, u"C:\\x").error == 123);
    CHECK(rooted(0, root, 1, u"\\\\.\\pipe\\x").error == 123);
    CHECK(rooted(0, FirstFile, 1, u"x").error == 3);
    CHECK(file_count == count);
    m = rooted(0, root, 1 | AcceptDirectory | RequireDirectory, u"Dir");
    CHECK(m.value != ~0ul && file_count == count + 1);
    u64 child = m.value;
    // A worker must not resolve another process's directory handle,
    // inject a path into a handle query or escape via a wire-format name.
    volume_serial = 0x124567898ul;
    root_time(123456789);
    m = (Message){.op = VolumeInfo, .value = child, .a = 1};
    object_request(1, &m);
    CHECK(!m.value && !m.n && m.error == 6);
    m = (Message){.op = VolumeInfo, .value = child, .a = 1, .n = 2, .data = {'x'}};
    object_request(0, &m);
    CHECK(!m.value && !m.n && m.error == 87);
    m = (Message){.op = VolumeInfo, .n = 4, .data = {'.', 0, '.'}};
    object_request(0, &m);
    CHECK(!m.value && !m.n && m.error == 123);
    m = (Message){.op = VolumeInfo, .value = child, .a = 1, .error = 88};
    object_request(0, &m);
    CHECK(m.value && m.n == 16 && m.error == 88 && m.a == volume_used && m.b == VolumeBytes);
    CHECK(decode(m.data, 8) == volume_serial && decode(m.data + 8, 8) == volume_root_file.created);
    CHECK(rooted(0, root, 3, u"dir").error == FileIsDirectory);
    CHECK(rooted(0, child, 1, u"123456789012345678901234567890123456789012345678901234567890")
              .error == 206);
    m = (Message){.op = WriteDisk, .value = child, .n = 1};
    object_request(0, &m);
    CHECK(!m.value && m.error == 1 && !m.n);
    m = (Message){.op = ResizeDisk, .value = child, .a = 1};
    object_request(0, &m);
    CHECK(!m.value && m.error == 1 && !lookup(0, child)->file->length);
    m = (Message){.op = CreateSection, .value = child, .a = 4, .b = 16};
    object_request(0, &m);
    CHECK(!m.value && m.error == 5 && !lookup(0, child)->file->length);
    m = (Message){
        .op = QueryDirectory, .value = child, .a = 12, .c = 128, .n = 4, .data = {'x', 0, '\\'}};
    object_request(0, &m);
    CHECK(m.value == 0xc0000033u && !m.n);
    m = (Message){.op = QueryDirectory, .value = child, .a = 12, .c = 128};
    object_request(1, &m);
    CHECK(m.value == 0xc0000008u && !m.n);
    CHECK(at(1, RemoveFolder, u"dir").value);
    CHECK(lookup(0, child)->file->pending);
    CHECK(rooted(0, child, 1, u"x").error == 5);
    release(lookup(0, child));
    CHECK(file_count == count);
    release(lookup(0, root));
    CHECK(rooted(0, root, 1, u"x").error == 6);
}
static void name_cases(void) {
    for (unsigned c = 32; c < 127; c++) {
        u16 sample[] = {'a', c, 'z'};
        int reserved = c == 34 || c == 42 || c == 47 || c == 58 || c == 60 || c == 62 || c == 63 ||
                       c == 92 || c == 124;
        CHECK(disk_component(sample, 3, 0) == !reserved);
        CHECK(disk_component(sample, 3, 1) == (!reserved || c == 42 || c == 63));
    }
    unsigned original = file_count;
    Message m = rooted(0, 0, 1, u"old");
    CHECK(m.value != ~0ul);
    u64 first = m.value;
    m = rooted(0, 0, 1, u"new");
    CHECK(m.value != ~0ul);
    u64 second = m.value;
    MemoryFile *target = lookup(0, second)->file;
    u64 identity = lookup(0, first)->file->identity;
    Message change = {
        .op = RenameDisk, .a = 1, .value = first, .n = 6, .data = {'n', 0, 'e', 0, 'w'}};
    m = change;
    object_request(0, &m);
    CHECK(!m.value && m.error == 5);
    m = (Message){
        .op = OpenDisk, .a = 0x10000, .b = 7, .c = 3, .n = 6, .data = {'o', 0, 'l', 0, 'd'}};
    object_request(0, &m);
    CHECK(m.value != ~0ul);
    change.value = m.value;
    m = change;
    object_request(1, &m);
    CHECK(!m.value && m.error == 6);
    m = change;
    object_request(0, &m);
    CHECK(!m.value && m.error == 5 && lookup(0, second)->file == target);
    CHECK(lookup(0, first)->file->name.ch[0] == 'o');
    m = change;
    m.a = 0x83;
    object_request(0, &m);
    CHECK(!m.value && m.error == 50 && !target->pending);
    // A POSIX replacement cannot override a denied delete share, or a
    // live image reference, even when a worker bypasses the Win32 checks.
    Handle *reader = lookup(0, second);
    CHECK(reader->share == 7);
    for (unsigned i = 0; i < 2; ++i) {
        reader->share = i ? 3 : 0;
        m = change;
        object_request(0, &m);
        CHECK(!m.value && m.error == 5 && !target->pending);
        m = change;
        m.a = 3;
        object_request(0, &m);
        CHECK(!m.value && m.error == 32 && !target->pending);
        CHECK(reader->file == target && lookup(0, first)->file->identity == identity);
    }
    reader->share = 7;
    target->image_owners = 1;
    m = change;
    m.a = 3;
    object_request(0, &m);
    CHECK(!m.value && m.error == 32 && !target->pending);
    target->image_owners = 0;
    CHECK(lookup(0, first)->file->name.ch[0] == 'o' && target->name.ch[0] == 'n');
    release(lookup(0, second));
    m = change;
    m.b = second;
    object_request(0, &m);
    CHECK(!m.value && m.error == 6);
    m = change;
    m.c = 1;
    m.b = first;
    object_request(0, &m);
    CHECK(!m.value && m.error == 87);
    m = change;
    m.n = 8;
    memcpy(m.data, u"..\\x", 8);
    object_request(0, &m);
    CHECK(!m.value && m.error == 123);
    m = change;
    m.a = 0;
    object_request(0, &m);
    CHECK(!m.value && m.error == 183 && file_count == original + 2);
    m = change;
    object_request(0, &m);
    CHECK(m.value && file_count == original + 1);
    CHECK(lookup(0, first)->file->name.ch[0] == 'n' &&
          lookup(0, first)->file->identity == identity);
    m = change;
    object_request(0, &m);
    CHECK(m.value && file_count == original + 1);
    Message path = {.op = PathDetails, .n = 6, .data = {'N', 0, 'E', 0, 'W'}};
    unsigned open_count = opens[0];
    for (unsigned i = 0; i < OpenCount + 1; i++) {
        m = path;
        object_request(0, &m);
        CHECK(m.value && m.n == DetailsName + 8 && decode(m.data + 40, 8) == identity);
    }
    CHECK(opens[0] == open_count);
    m = path;
    m.op = UnlinkDisk;
    object_request(0, &m);
    CHECK(m.value && lookup(0, first)->file->pending);
    release(lookup(0, first));
    release(lookup(0, change.value));
    CHECK(file_count == original);
}
// Generate a new private fixture with a valid generation and CRC. The old
// format had no FILETIME fields. The other cases must fail semantic checks.
static unsigned add_record(unsigned pos, const u16 *name, u16 flags) {
    unsigned n = 0;
    while (name[n])
        n++;
    encode(snapshot + pos, 2, n);
    encode(snapshot + pos + 2, 2, flags);
    memcpy(snapshot + pos + 4, name, 2 * n);
    return pos + 4 + 2 * n;
}
static void fixture(char kind, const char *path) {
    state_open(path, 1);
    memcpy(snapshot, state_magic, 8);
    state_io(Pwrite, snapshot, SlotBytes, SlotBytes);
    unsigned count = 1, pos = PrefixBytes;
    switch (kind) {
    case 'P':
        pos = add_record(pos, u"aarch64.exe", 1);
        snapshot[pos++] = 17;
        break;
    case 'v':
        pos = add_record(pos, u"訪問.bin", 1);
        snapshot[pos++] = 17;
        break;
    case 'p':
        pos = add_record(pos, u"missing\\file", 0);
        break;
    case 'j':
        pos = add_record(pos, u"..\\x", 0);
        break;
    case 'd':
        pos = add_record(pos, u"A", 0);
        pos = add_record(pos, u"a", 0);
        count++;
        break;
    case 't':
        pos = add_record(pos, u"A", StoredTimes);
        encode(snapshot + pos + 8, 8, ~0ul);
        pos += 24;
        break;
    case 'n':
        pos = add_record(pos, u"A", StoredDirectory | StoredTimes | 1);
        pos += 25;
        break;
    case 's':
        pos = add_record(pos, u"A", StoredTimes);
        pos += 23;
        break;
    case 'k':
    case 'w':
    case 'e':
    case 'r':
    case 'b':
    case 'a':
    case 'm':
    case 'o':
    case 'h':
    case 'y':
    case 'g':
        // Legacy v1 or a bad identity field with a valid outer checksum.
        count = 2;
        if (kind == 'e') {
            pos = add_record(pos, u"A", StoredDirectory | StoredTimes);
            pos += 24;
        } else
            pos = add_record(pos, u"A", 0);
        pos = add_record(pos, u"B", 0);
        memcpy(snapshot + pos, id_marker, 8);
        if (kind == 'k' || kind == 'w' || kind == 'e')
            snapshot[pos + 7] = 3;
        encode(snapshot + pos + 8, 8, kind == 'o' ? 0 : 12);
        encode(snapshot + pos + 16, 8, kind == 'h' ? ~0ul : 2);
        if (kind == 'g') {
            snapshot[pos + 7] = 1;
            pos += LegacyHeader;
        } else {
            encode(snapshot + pos + 24, 8, kind == 'y' ? 0 : 133433000000000000ul);
            pos += IdentityHeader;
        }
        for (unsigned i = 0; i < count; i++) {
            encode(snapshot + pos, 8, kind == 'b' ? 1 : kind == 'm' ? 3 : i + 1);
            encode(snapshot + pos + 16, 4, kind == 'a' || (kind == 'e' && !i) ? 16 : 32);
            pos += IdentityRow;
        }
        if (kind == 'r')
            pos--;
        if (kind == 'k' || kind == 'w' || kind == 'e') {
            encode(snapshot + pos, 4, kind == 'k' ? 0 : kind == 'w' ? 4 : 1);
            pos += 4;
        }
        break;
    case 'x':
        pos = add_record(pos, u"A", StoredLong | StoredTimes | 1);
        break;
    case 'i':
        pos = add_record(pos, u"A", StoredTimes | (FileBytes + 1));
        break;
    case 'u':
    case 'z':
    case 'q':
        // Canonical large records have a fixed header, then the counted
        // UTF-16 name, three timestamps and exactly the indicated bytes.
        count = kind == 'q' ? 2 : 1;
        for (unsigned i = 0; i < count; i++) {
            encode(snapshot + pos, 2, 1);
            encode(snapshot + pos + 2, 2, StoredLong | StoredTimes);
            encode(snapshot + pos + 4, 4, kind == 'q' ? 40000 : kind == 'z' ? 0 : 0xffffffffu);
            encode(snapshot + pos + 8, 2, 'a' + i);
            pos += 34 + (kind == 'q' ? 40000 : 0);
        }
        break;
    default:
        quit(2);
    }
    encode(snapshot + 8, 8, 1);
    encode(snapshot + 16, 4, pos);
    encode(snapshot + 24, 4, count);
    encode(snapshot + 20, 4, state_crc(snapshot, pos));
    state_io(Pwrite, snapshot, pos, 0);
    state_sync();
}
static void note(Name name, const u16 *expected, unsigned bytes) {
    const MemoryFile *f = find_disk(&name);
    CHECK(f && !f->directory && f->length == bytes);
    for (unsigned i = 0; i < bytes; i++)
        CHECK(f->bytes[i] == ((const u8 *)expected)[i]);
}
#include "inkpad/verify.h"
#include "stamp/verify.h"
#include "courier/verify.h"
#include "daybook/verify.h"
#include "worklog/verify.h"
#include "appdesk/verify.h"
#include "shelf/verify.h"
#include "kanban/verify.h"
static void verify_notes(const char *path, unsigned round) {
    static const u16 draft[] = u"\ufeff東京の予定\r\n後三時";
    static const u16 first[] = u"\ufeff東京の予定\r\n後三時に出発日本。";
    static const u16 second[] = u"\ufeff会議\r\n月曜日";
    static Registry keys;
    registry = &keys;
    state_open(path, 0);
    state_load();
    if (round == 21) {
        static const u16 text[] = u"\ufeff東京の予定\r\n午後三時に出発日本";
        CHECK(file_count == 2 && disk_directory(&(Name){u"文机"}));
        note((Name){u"文机\\メモ01.txt"}, text, sizeof text - 2);
        return;
    }
    if (round == 20) {
        CHECK(file_count == 0 && !state_dirty);
        return;
    }
    if (round == 18 || round == 19) {
        // Four independent files. Check the layout and UTF-16 padding
        // without including any guest headers or relying on its reader.
        static const u16 lines[4][4][12] = {
            {u"便せんと切手", u"青い封筒"},
            {u"明日１０時に電話"},
            {u"午後に図書館へ", u"予約の本を返す"},
            {u"雨の日は早めに"}
        };
        CHECK(file_count == 4);
        for (unsigned i = 0; i < 4; i++) {
            Name name = {u"付箋１.dat"};
            name.ch[2] += i;
            const MemoryFile *f = find_disk(&name);
            CHECK(f && !f->directory && f->length == 104);
            CHECK(decode(f->bytes, 4) == 0x314e4249);
            CHECK(decode(f->bytes + 4, 4) == (i == 1 || (i == 2 && round == 19)));
            for (unsigned row = 0; row < 4; row++)
                for (unsigned col = 0; col < 12; col++)
                    CHECK(decode(f->bytes + 8 + 24 * row + 2 * col, 2) == lines[i][row][col]);
        }
        return;
    }
    if (round == 16 || round == 17) {
        static const u16 coast[][16] = {u"\ufeff横浜・通常便・小箱・指定なし",
                                        u"\ufeff大阪・通常便・小箱・指定なし"};
        static const u16 hill[][16] = {u"\ufeff京都・通常便・小箱・指定なし",
                                       u"\ufeff神戸・通常便・小箱・指定なし"};
        const u16(*slips)[16] = round == 16 ? coast : hill;
        CHECK(file_count == 2);
        note((Name){u"東京店配送票.txt"}, slips[0], sizeof coast[0] - 2);
        note((Name){u"大阪店配送票.txt"}, slips[1], sizeof coast[0] - 2);
        return;
    }
    if (round == 15) {
        static const u16 tokyo[] = u"\ufeff名古屋・速達便・中箱・午前中";
        static const u16 osaka[] = u"\ufeff札幌・冷蔵便・大箱・18～20時";
        CHECK(file_count == 2);
        note((Name){u"東京店配送票.txt"}, tokyo, sizeof tokyo - 2);
        note((Name){u"大阪店配送票.txt"}, osaka, sizeof osaka - 2);
        return;
    }
    if (round == 14) {
        static const u16 slip[] = u"\ufeff名古屋・速達便・中箱・午前中";
        CHECK(file_count == 1);
        note((Name){u"配送見本.txt"}, slip, sizeof slip - 2);
        return;
    }
    if (round >= 10 && round <= 13) {
        // Compare the serialized volume independently of both DLLs.
        CHECK(file_count == 10 && disk_directory(&(Name){u"受信"}) &&
              disk_directory(&(Name){u"保管"}));
        unsigned filed = round == 10 ? 0xc5 : round == 11 ? 0x44 : round == 13 ? 0xc0 : 0;
#define TICKET(id, path, body)                                                                     \
    note((filed & (1u << ((id) - 1))) ? (Name){u"保管\\" path u".txt"}                             \
                                      : (Name){u"受信\\" path u".txt"},                            \
         u"\ufeff" body, sizeof(u"\ufeff" body) - 2)
        TICKET(1, u"01　会場予約", u"企画部\r\n多目的室　午前");
        TICKET(2, u"02　納品確認", u"営業部\r\n試作品　十二点");
        TICKET(3, u"03　撮影依頼", u"広報室\r\n庭園の写真");
        TICKET(4, u"04　交通費精算", u"経理部\r\n大阪出張　往復");
        TICKET(5, u"05　備品発注", u"総務課\r\n封筒と便箋");
        TICKET(6, u"06　図面の確認", u"設計室\r\n展示台の寸法");
        TICKET(7, u"07　展示計画", u"企画部\r\n春の企画展");
        TICKET(8, u"08　校正依頼", u"編集部\r\n図録の初稿");
#undef TICKET
        return;
    }
    if (round == 8 || round == 9) {
        static const u16 sencha[] = u"\ufeff店頭・通常 01 煎茶";
        static const u16 matcha[] = u"\ufeff店頭・通常 01 抹茶";
        _Static_assert(sizeof sencha == sizeof matcha, "same record size");
        const u16 *order = round == 8 ? sencha : matcha;
        CHECK(file_count == 2);
        note((Name){u"東京店注文票.txt"}, order, sizeof sencha - 2);
        note((Name){u"大阪店注文票.txt"}, order, sizeof sencha - 2);
        return;
    }
    if (round == 7) {
        static const u16 tokyo[] = u"\ufeff配送・至急 04 日本茶";
        static const u16 osaka[] = u"\ufeff店頭・通常 12 日本茶と紅茶";
        CHECK(file_count == 2);
        note((Name){u"東京店注文票.txt"}, tokyo, sizeof tokyo - 2);
        note((Name){u"大阪店注文票.txt"}, osaka, sizeof osaka - 2);
        return;
    }
    if (round == 6) {
        static const u16 text[] = u"\ufeffキョウはてんき";
        CHECK(file_count == 2 && disk_directory(&(Name){u"文机"}));
        note((Name){u"文机\\メモ01.txt"}, text, sizeof text - 2);
        return;
    }
    if (round == 4) {
        CHECK(file_count == 1 && disk_directory(&(Name){u"文机"}) &&
              !find_disk(&(Name){u"文机\\メモ01.txt"}));
        return;
    }
    CHECK(file_count == (round == 1 || round == 2 ? 2u : 3u) && disk_directory(&(Name){u"文机"}));
    if (round == 5) {
        static const u16 text[] = u"\ufeff出発の予定\r\n上野駅で集合";
        note((Name){u"文机\\メモ01.txt"}, text, sizeof text - 2);
        note((Name){u"文机\\メモ02.txt"}, text, sizeof text - 2);
        return;
    }
    if (round == 3) {
        static const u16 *const phrases[] = {u"日本語A", u"東京B。"};
        u16 expected[961] = {0xfeff};
        for (unsigned i = 0; i < 2; i++) {
            for (unsigned j = 0; j < 240; j++)
                memcpy(expected + 1 + 4 * j, phrases[i], 8);
            note(i ? (Name){u"文机\\メモ02.txt"} : (Name){u"文机\\メモ01.txt"}, expected,
                 sizeof expected);
        }
        return;
    }
    if (round == 1)
        note((Name){u"文机\\メモ01.txt"}, draft, sizeof draft - 2);
    else
        note((Name){u"文机\\メモ01.txt"}, first, sizeof first - 2);
    if (!round)
        note((Name){u"文机\\メモ02.txt"}, second, sizeof second - 2);
}
#include "deskpack/check.h"
// Change a single trailing byte without invalidating the state checksum.
// Even padding outside an executable section must be covered by approval.
static void bundle_file(const char *mode, const char *path) {
    static Registry keys;
    static const Name items[] = {{u"仕分け64\\x86_64.exe"},
                                 {u"仕分け64\\IBCatalog.dll"},
                                 {u"仕分けARM\\aarch64.exe"},
                                 {u"仕分けARM\\IBCatalog.dll"}};
    registry = &keys;
    state_open(path, 0);
    state_load();
    if (mode[0] == 'Z') {
        CHECK(!file_count);
        return;
    }
    unsigned i = mode[1] - '0';
    MemoryFile *f = find_disk(i < 4 ? &items[i] : &(Name){u"aarch64.exe"});
    CHECK(f && !f->directory && f->length >= FileBytes);
    if (mode[0] == 'B') {
        CHECK(i < 4 && (file_count == 6 || file_count == 16));
        CHECK(disk_directory(&(Name){u"仕分け64"}) && disk_directory(&(Name){u"仕分けARM"}));
        CHECK(exact(Write, 1, f->bytes, f->length));
        return;
    }
    f->bytes[f->length - 1] ^= 1;
    state_dirty = 1;
    state_save();
}
// Load and migrate version 1 once. Simulate a later startup to ensure the
// stored creation time and preexisting identifiers survive the upgrade.
static void check_migration(const char *path, int first) {
    static Registry keys;
    registry = &keys;
    root_time(first ? 133433000000000000ul : 134433000000000000ul);
    state_open(path, 0);
    state_load();
    CHECK(state_dirty == first && volume_serial == 12 && last_file_index == 2);
    CHECK(file_count == 2 && files[0].identity == 1 && files[1].identity == 2);
    CHECK(volume_root_file.created == 133433000000000000ul);
    if (first)
        state_save();
}
// These checks run in three independent native processes. A deleted
// record between live files must not shift their allocation flags.
static void history(const char *path, unsigned phase) {
    static Registry keys;
    registry = &keys;
    state_open(path, 0);
    state_load();
    if (!phase) {
        CHECK(file_count == 0);
        disk_now = 133433000000000000ul;
        const u16 *names[] = {u"compact", u"skip", u"shrunk", u"large", u"empty"};
        for (unsigned i = 0; i < 5; i++) {
            Message m = at(0, OpenDisk, names[i]);
            CHECK(m.value && !m.error);
            MemoryFile *f = lookup(0, m.value)->file;
            CHECK(resize_contents(f, i < 2 ? 1 : 5000));
            if (i == 2 || i == 4)
                CHECK(resize_contents(f, i == 2 ? 1 : 0));
            if (i == 1)
                f->pending = 1;
            if (f->length)
                f->bytes[0] = (u8)(i + 13);
        }
        state_save();
        return;
    }
    CHECK(file_count == 4 && last_file_index == 5 && !state_dirty);
    static const unsigned sizes[] = {1, 1, 5000, 0};
    static const unsigned after[] = {8, 4096, 8192, 0};
    for (unsigned i = 0; i < 4; i++) {
        MemoryFile *f = files + i;
        CHECK(f->identity == (i ? i + 2 : 1));
        CHECK(f->length == (phase == 1 ? sizes[i] : 1));
        CHECK(f->nonresident == !!i);
        CHECK(stream_allocation(f, &f->name) == (phase == 1 ? after[i] : i ? 4096u : 8u));
        if (sizes[i])
            CHECK(f->bytes[0] == (i ? i + 14 : 13));
        CHECK(resize_contents(f, 1));
        CHECK(stream_allocation(f, &f->name) == (i ? 4096u : 8u));
    }
    if (phase == 1) {
        state_dirty = 1;
        state_save();
    }
}
// Verify the session's saved meter value outside the guest and renderer.
static void verify_meter(const char *path, unsigned expected) {
    static Registry keys;
    registry = &keys;
    state_open(path, 0);
    state_load();
    const MemoryFile *file = find_disk(&(Name){u"装置の値.dat"});
    CHECK(file_count == 1 && file && !file->directory && file->length == 8);
    CHECK(decode(file->bytes, 4) == 0x314d4249 && decode(file->bytes + 4, 4) == expected);
}
static int argument(const char *s, const char *t) {
    while (*s && *s == *t) {
        s++;
        t++;
    }
    return *s == *t;
}
void boot(long *args) {
    long normalized[4];
    if (args[0] == 5) {
        if (argument((const char *)args[2], "--state-scope")) {
            CHECK(set_state_scope((const char *)args[3]));
        } else {
            CHECK(argument((const char *)args[2], "--volume-kib"));
            volume_capacity = volume_size_option((const char *)args[3]);
            CHECK(volume_capacity);
            if (volume_capacity > BaseVolume)
                volume = reserve(volume_capacity);
        }
        normalized[0] = 3;
        normalized[1] = args[1];
        normalized[2] = args[4];
        normalized[3] = args[5];
        args = normalized;
    }
    if (args[0] == 1)
        directory_cases();
    else if (args[0] == 3 && argument((const char *)args[2], "NodeEmpty"))
        verify_node_record((const char *)args[3], 0, 0);
    else if (args[0] == 3 && argument((const char *)args[2], "Node42"))
        verify_node_record((const char *)args[3], 1, 42);
    else if (args[0] == 3 && argument((const char *)args[2], "Node43"))
        verify_node_record((const char *)args[3], 1, 43);
    else if (args[0] == 3 && argument((const char *)args[2], "Node44"))
        verify_node_record((const char *)args[3], 1, 44);
    else if (args[0] == 3 && argument((const char *)args[2], "Node45"))
        verify_node_record((const char *)args[3], 1, 45);
    else if (args[0] == 3 && argument((const char *)args[2], "NodeVersion"))
        verify_node_record((const char *)args[3], 2, 42);
    else if (args[0] == 3 && argument((const char *)args[2], "NodeLength"))
        verify_node_record((const char *)args[3], 3, 42);
    else if (args[0] == 3 && argument((const char *)args[2], "NodeRepeated"))
        verify_node_record((const char *)args[3], 4, 42);
    else if (args[0] == 3 && argument((const char *)args[2], "NodeReserved"))
        verify_node_record((const char *)args[3], 5, 42);
    else if (args[0] == 3 && argument((const char *)args[2], "NodeText"))
        verify_node_record((const char *)args[3], 6, 42);
    else if (args[0] == 3 && argument((const char *)args[2], "Meter18"))
        verify_meter((const char *)args[3], 18);
    else if (args[0] == 3 && argument((const char *)args[2], "Meter19"))
        verify_meter((const char *)args[3], 19);
    else if (args[0] == 3 && argument((const char *)args[2], "Meter20"))
        verify_meter((const char *)args[3], 20);
    else if (args[0] == 3 && argument((const char *)args[2], "Meter21"))
        verify_meter((const char *)args[3], 21);
    else if (args[0] == 3 && argument((const char *)args[2], "LayoutPack"))
        check_layout((const char *)args[3], 1, 1);
    else if (args[0] == 3 && argument((const char *)args[2], "LayoutCopy"))
        check_layout((const char *)args[3], 0, 1);
    else if (args[0] == 3 && argument((const char *)args[2], "LayoutRead"))
        check_layout((const char *)args[3], 1, 0);
    else if (args[0] == 3 && argument((const char *)args[2], "LayoutCheck"))
        check_layout((const char *)args[3], 0, 0);
    else if (args[0] == 2)
        verify_notes((const char *)args[2], 0);
    else if (args[0] == 3 && (argument((const char *)args[2], "InkEast") ||
                              argument((const char *)args[2], "InkWest")))
        verify_inkpad((const char *)args[3], argument((const char *)args[2], "InkWest"), InkDirect);
    else if (args[0] == 3 && (argument((const char *)args[2], "InkInstalledEast") ||
                              argument((const char *)args[2], "InkInstalledWest")))
        verify_inkpad((const char *)args[3], argument((const char *)args[2], "InkInstalledWest"),
                      InkInstalled);
    else if (args[0] == 3 && (argument((const char *)args[2], "InkRemovedEast") ||
                              argument((const char *)args[2], "InkRemovedWest")))
        verify_inkpad((const char *)args[3], argument((const char *)args[2], "InkRemovedWest"),
                      InkRemoved);
    else if (args[0] == 3 && argument((const char *)args[2], "PackFit"))
        deskpack_space((const char *)args[3], 0);
    else if (args[0] == 3 && argument((const char *)args[2], "PackShort"))
        deskpack_space((const char *)args[3], 1);
    else if (args[0] == 3 && argument((const char *)args[2], "PackKept"))
        deskpack_space((const char *)args[3], 2);
    else if (args[0] == 3 && argument((const char *)args[2], "PackRolledBack"))
        deskpack_space((const char *)args[3], 3);
    else if (args[0] == 3 && (*(char *)args[2] == 'p' || *(char *)args[2] == 'x') &&
             ((char *)args[2])[1])
        deskpack((const char *)args[2], (const char *)args[3]);
    else if (args[0] == 3 && argument((const char *)args[2], "HistoryStart"))
        history((const char *)args[3], 0);
    else if (args[0] == 3 && argument((const char *)args[2], "ViewerNote"))
        verify_notes((const char *)args[3], 21);
    else if (args[0] == 3 && (argument((const char *)args[2], "EmptyOrders") ||
                              argument((const char *)args[2], "NoFiles")))
        verify_notes((const char *)args[3], 20);
    else if (args[0] == 3 && argument((const char *)args[2], "HistoryNext"))
        history((const char *)args[3], 1);
    else if (args[0] == 3 && argument((const char *)args[2], "HistoryRead"))
        history((const char *)args[3], 2);
    else if (args[0] == 3 && argument((const char *)args[2], "Bitmap"))
        verify_stamps((const char *)args[3], 0);
    else if (args[0] == 3 && argument((const char *)args[2], "Cobalt"))
        verify_stamps((const char *)args[3], 2);
    else if (args[0] == 3 && argument((const char *)args[2], "AppDesk"))
        verify_appdesk((const char *)args[3], 0);
    else if (args[0] == 3 && argument((const char *)args[2], "DeskLinks"))
        verify_appdesk((const char *)args[3], 10);
    else if (args[0] == 3 && argument((const char *)args[2], "AppEast"))
        verify_appdesk((const char *)args[3], 3);
    else if (args[0] == 3 && argument((const char *)args[2], "AppWest"))
        verify_appdesk((const char *)args[3], 4);
    else if (args[0] == 3 && argument((const char *)args[2], "TallEast"))
        verify_appdesk((const char *)args[3], 8);
    else if (args[0] == 3 && argument((const char *)args[2], "TallWest"))
        verify_appdesk((const char *)args[3], 9);
    else if (args[0] == 3 && argument((const char *)args[2], "AppDate"))
        verify_appdesk((const char *)args[3], 1);
    else if (args[0] == 3 && argument((const char *)args[2], "AppResume"))
        verify_appdesk((const char *)args[3], 2);
    else if (args[0] == 3 && argument((const char *)args[2], "DeskTall"))
        verify_appdesk((const char *)args[3], 5);
    else if (args[0] == 3 && argument((const char *)args[2], "DeskTallDate"))
        verify_appdesk((const char *)args[3], 6);
    else if (args[0] == 3 && argument((const char *)args[2], "DeskTallResume"))
        verify_appdesk((const char *)args[3], 7);
    else if (args[0] == 3 && argument((const char *)args[2], "Worklog"))
        verify_worklog((const char *)args[3]);
    else if (args[0] == 3 && (argument((const char *)args[2], "WorklogEast") ||
                              argument((const char *)args[2], "WorklogWest")))
        verify_timed_log((const char *)args[3], argument((const char *)args[2], "WorklogWest"));
    else if (args[0] == 3 && argument((const char *)args[2], "Daybook"))
        verify_daybooks((const char *)args[3], 0);
    else if (args[0] == 3 && argument((const char *)args[2], "DaybookEast"))
        verify_daybooks((const char *)args[3], u"東の予定");
    else if (args[0] == 3 && argument((const char *)args[2], "DaybookWest"))
        verify_daybooks((const char *)args[3], u"西の予定");
    else if (args[0] == 3 && argument((const char *)args[2], "Sticky"))
        verify_notes((const char *)args[3], 18);
    else if (args[0] == 3 && argument((const char *)args[2], "StickyNext"))
        verify_notes((const char *)args[3], 19);
    else if (args[0] == 3 && argument((const char *)args[2], "ShelfCheck"))
        verify_shelf((const char *)args[3], 0);
    else if (args[0] == 3 &&
             (argument((const char *)args[2], "Board") || argument((const char *)args[2], "Asahi")))
        verify_board((const char *)args[3], 0, 0);
    else if (args[0] == 3 && argument((const char *)args[2], "Yuuhi"))
        verify_board((const char *)args[3], 0, 1);
    else if (args[0] == 3 && argument((const char *)args[2], "BoardNext"))
        verify_board((const char *)args[3], 1, 0);
    else if (args[0] == 3 && argument((const char *)args[2], "TimedBoard"))
        verify_board((const char *)args[3], 2, 0);
    else if (args[0] == 3 && (argument((const char *)args[2], "Shelf") ||
                              argument((const char *)args[2], "Hinoki")))
        verify_shelf((const char *)args[3], 1);
    else if (args[0] == 3 && argument((const char *)args[2], "ShelfNext"))
        verify_shelf((const char *)args[3], 2);
    else if (args[0] == 3 && argument((const char *)args[2], "Shirakaba"))
        verify_shelf((const char *)args[3], 3);
    else if (args[0] == 3 && argument((const char *)args[2], "Kaede"))
        verify_notices((const char *)args[3], 2);
    else if (args[0] == 3 && (argument((const char *)args[2], "Courier") ||
                              argument((const char *)args[2], "Sakura")))
        verify_notices((const char *)args[3], 0);
    else if (args[0] == 3 && argument((const char *)args[2], "CourierNext"))
        verify_notices((const char *)args[3], 1);
    else if (args[0] == 3 && (argument((const char *)args[2], "Stamps") ||
                              argument((const char *)args[2], "Ochre")))
        verify_stamps((const char *)args[3], 1);
    else if (args[0] == 3 && argument((const char *)args[2], "Seaside"))
        verify_notes((const char *)args[3], 16);
    else if (args[0] == 3 && argument((const char *)args[2], "Hillside"))
        verify_notes((const char *)args[3], 17);
    else if (args[0] == 3 && (*(char *)args[2] == 'G' || *(char *)args[2] == 'H'))
        check_migration((const char *)args[3], *(char *)args[2] == 'G');
    else if (args[0] == 3 &&
             (*(char *)args[2] == 'T' || *(char *)args[2] == 'B' || *(char *)args[2] == 'Z'))
        bundle_file((const char *)args[2], (const char *)args[3]);
    else if (args[0] == 3 && *(char *)args[2] == 'l')
        verify_notes((const char *)args[3], 3);
    else if (args[0] == 3 && *(char *)args[2] == 'Q')
        verify_notes((const char *)args[3], 15);
    else if (args[0] == 3 && *(char *)args[2] == 'D')
        verify_notes((const char *)args[3], 14);
    else if (args[0] == 3 && *(char *)args[2] == 'C')
        verify_notes((const char *)args[3], 6);
    else if (args[0] == 3 && *(char *)args[2] == 'F')
        verify_notes((const char *)args[3], 7);
    else if (args[0] == 3 && *(char *)args[2] == 'S')
        verify_notes((const char *)args[3], 8);
    else if (args[0] == 3 && *(char *)args[2] == 'M')
        verify_notes((const char *)args[3], 9);
    else if (args[0] == 3 && *(char *)args[2] == 'A')
        verify_notes((const char *)args[3], 10);
    else if (args[0] == 3 && *(char *)args[2] == 'I')
        verify_notes((const char *)args[3], 11);
    else if (args[0] == 3 && *(char *)args[2] == 'R')
        verify_notes((const char *)args[3], 12);
    else if (args[0] == 3 && *(char *)args[2] == 'L')
        verify_notes((const char *)args[3], 13);
    else if (args[0] == 3 && *(char *)args[2] == 'W')
        verify_notes((const char *)args[3], 5);
    else if (args[0] == 3 && *(char *)args[2] == 'E')
        verify_notes((const char *)args[3], 4);
    else if (args[0] == 3 && (*(char *)args[2] == '1' || *(char *)args[2] == '2'))
        verify_notes((const char *)args[3], *(char *)args[2] - '0');
    else if (args[0] == 3)
        fixture(*(char *)args[2], (const char *)args[3]);
    else
        quit(2);
    quit(0);
}

// Exercise the two accepted extended namespaces without a host path.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/session.h"
static _Noreturn void fail(const char *what, u64 n) {
    (void)what;
    (void)n;
    quit(254);
}
#include "../src/memory.h"
#include "../src/nt.h"
#include "../src/apis.h"
#include "../src/nls.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
static unsigned requests;
static u64 rpc(Message *m) {
    requests++;
    m->error = last_error;
    object_request(0, m);
    last_error = m->error;
    return m->value;
}
#include "../src/location.h"
#include "../src/drive.h"
#define PARSE(s) resolve_counted((const u8 *)(u##s), sizeof(u##s) - 2, 0, &path)
#define OP(id, ...) volume_api(Api##id, (u64[]){__VA_ARGS__})
static void reject(void) {
    ResolvedPath path;
    CHECK(!PARSE("\\\\?\\C:\\"));
    CHECK(!PARSE("\\\\?\\C:\\other\\name"));
    CHECK(!PARSE("\\\\?\\C:\\Inchiki2\\name"));
    CHECK(!PARSE("\\\\?\\C:\\Inchiki\\..\\name"));
    CHECK(!PARSE("\\\\?\\C:\\Inchiki\\a\\..\\name"));
    CHECK(!PARSE("\\\\?\\C:\\Inchiki\\.\\name"));
    CHECK(!PARSE("\\\\?\\C:\\Inchiki\\a\\\\name"));
    CHECK(!PARSE("\\\\?\\C:\\Inchiki\\a/name"));
    CHECK(!PARSE("\\\\?\\C:\\Inchiki\\CON.ext"));
    CHECK(!PARSE("\\\\?\\C:\\Inchiki\\test:stream"));
    CHECK(!PARSE("\\\\?\\UNC\\remote\\share"));
    CHECK(!PARSE("\\\\?\\GLOBALROOT\\Device\\name"));
    CHECK(!PARSE("\\\\?\\D:\\Inchiki\\test"));
    CHECK(!PARSE("\\\\?\\Volume{494e4348-0123-8000-8000-456789abcdee}\\Inchiki\\a"));
    CHECK(!PARSE("\\\\?\\Volume{494e4348-0123-8000-8000-456789abcdef}\\other\\a"));
    CHECK(!PARSE("\\\\?\\Volume{494e4348-0123-8000-8000-456789abcdef}\\Inchiki\\..\\a"));
    CHECK(requests == 1 && !file_count && !opens[0]);
}
static void roundtrip(const u16 *name, unsigned bytes, unsigned form) {
    const u64 input = STACK + StackSize - bytes;
    memcpy(access_at(input, bytes, W), name, bytes);
    ResolvedPath path;
    CHECK(resolve_path(input, 1, 0, &path) && !path.trailing && path.form == form);
    CHECK(same_disk_name(&path.relative, &(Name){u"日本語\\原稿.md"}));
    u64 out = STACK + 4096;
    u32 n = location_api(ApiGetFullPathNameW, (u64[]){input, bytes / 2, out, STACK});
    CHECK(n + 1 == bytes / 2 && load(STACK, 8) == out + bytes - sizeof(u"原稿.md"));
    for (unsigned i = 0; i < bytes; i += 2)
        CHECK(load(out + i, 2) == name[i / 2]);
    Message m = {.op = OpenDisk, .a = 1, .b = 7, .c = 3};
    CHECK(file_argument(&m, input, 1) && m.n == sizeof(u"日本語\\原稿.md") - 2);
    u64 handle = rpc(&m);
    CHECK(handle != ~0ul);
    unsigned kind = form == ExtendedGuid ? 1 : 0;
    CHECK(OP(GetFinalPathNameByHandleW, handle, 0, 0, kind) == bytes / 2);
    CHECK(OP(GetFinalPathNameByHandleW, handle, out, bytes / 2, kind) == bytes / 2 - 1);
    for (unsigned i = 0; i < bytes; i += 2)
        CHECK(load(out + i, 2) == name[i / 2]);
    // The five kanji occupy ten bytes in CP932. At exactly the number
    // of bytes excluding the terminator the ANSI interface leaves output alone.
    unsigned encoded = bytes / 2 - 1 + 5;
    CHECK(OP(GetFinalPathNameByHandleA, handle, 0, 0, kind) == encoded);
    save(out, 1, '-');
    CHECK(OP(GetFinalPathNameByHandleA, handle, out, encoded, kind) == encoded &&
          load(out, 1) == '-');
    CHECK(OP(GetFinalPathNameByHandleA, handle, out, encoded + 1, kind) == encoded &&
          !load(out + encoded, 1));
    ResolvedPath converted;
    CHECK(resolve_path(out, 0, 0, &converted) && converted.form == form);
    CHECK(same_disk_name(&converted.relative, &path.relative));
    release(lookup(0, handle));
}
void boot(void) {
    volume_serial = 0x0123456789abcdeful;
    reject();
    files[0] = (MemoryFile){.directory = 1, .name = {u"日本語"}};
    files[1] = (MemoryFile){.name = {u"日本語\\原稿.md"}};
    file_count = 2;
    static const u16 dos[] = u"\\\\?\\C:\\Inchiki\\日本語\\原稿.md";
    static const u16 guid[] =
        u"\\\\?\\Volume{494e4348-0123-8000-8000-456789abcdef}\\Inchiki\\日本語\\原稿.md";
    roundtrip(dos, sizeof dos, ExtendedDos);
    roundtrip(guid, sizeof guid, ExtendedGuid);
    CHECK(!OP(GetFinalPathNameByHandleW, FirstFile, STACK, 512, 0) && last_error == 6);
    CHECK(file_count == 2 && opens[0] == 2 && !opens[1]);
    quit(0);
}

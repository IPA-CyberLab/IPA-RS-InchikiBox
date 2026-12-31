#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/session.h"
static _Noreturn void fail(const char *s, u64 n) {
    (void)s;
    (void)n;
    quit(254);
}
#include "../src/memory.h"
#include "../src/ntname.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
static Message m = {.op = OpenDisk, .a = 3, .b = 3, .c = 1};
static void setup(const u16 *s, unsigned bytes) {
    memset(stack, 0, sizeof stack);
    u64 desc = STACK + 48;
    // The string ends exactly at the mapping boundary, without a NUL.
    u64 input = STACK + StackSize - bytes;
    save(STACK, 4, 48);
    save(STACK + 24, 4, 0x42);
    save(STACK + 16, 8, desc);
    save(desc, 2, bytes);
    save(desc + 2, 2, bytes + 128);
    save(desc + 8, 8, input);
    memcpy(access_at(input, bytes, W), s, bytes);
}
#define SET(s) setup(u##s, sizeof(u##s) - 2)
void boot(void) {
    SET("\\??\\C:\\INchiki\\手紙.Txt");
    CHECK(!native_name(&m, STACK) && m.inherit && m.n == 12);
    CHECK(decode(m.data, 2) == 0x624b);
    object_open(0, &m);
    CHECK(m.value == FirstFile && file_count == 1);
    CHECK(native_name(&m, 0) == NtBadParameter);
    save(STACK, 4, 40);
    CHECK(native_name(&m, STACK) == NtBadParameter);
    save(STACK, 4, 48);
    for (unsigned i = 8; i <= 40; i += 8) {
        if (i == 16 || i == 24)
            continue;
        save(STACK + i, 8, 1);
        CHECK(native_name(&m, STACK) == NtUnsupported);
        save(STACK + i, 8, 0);
    }
    save(STACK + 24, 4, 0x240);
    CHECK(native_name(&m, STACK) == NtUnsupported);
    save(STACK + 24, 4, 64);
    save(STACK + 48, 2, 3);
    CHECK(native_name(&m, STACK) == NtBadName);
    save(STACK + 48, 2, 0);
    CHECK(native_name(&m, STACK) == NtBadName);
    save(STACK + 48, 2, 20);
    save(STACK + 50, 2, 16);
    CHECK(native_name(&m, STACK) == NtBadName);
    save(STACK + 50, 2, 20);
    save(STACK + 56, 8, 0);
    CHECK(native_name(&m, STACK) == NtFault);
    SET("\\??\\C:\\Inchiki2\\file");
    CHECK(native_name(&m, STACK) == NtBadPath);
    SET("\\Device\\HarddiskVolume1\\file");
    CHECK(native_name(&m, STACK) == NtBadPath);
    SET("\\??\\C:\\Inchiki\\..\\x");
    CHECK(!native_name(&m, STACK));
    object_open(0, &m);
    CHECK(m.value == ~0ul && m.error == 123 && file_count == 1);
    SET("\\??\\C:\\Inchiki\\A\0B");
    CHECK(!native_name(&m, STACK));
    object_open(0, &m);
    CHECK(m.error == 123 && m.value == ~0ul && file_count == 1);
    SET("\\??\\C:\\Inchiki\\ABCDEFGHABCDEFGHABCDEFGHABCDEFGHABCDEFGHABCDEFGHABCDEFGHABCDEFGH");
    CHECK(native_name(&m, STACK) == 0xc0000106u);
    SET("\\??\\X");
    CHECK(native_name(&m, STACK) == NtBadPath);
    CHECK(!file_object_name(&m, STACK, 1) && m.op == NativeDeviceOpen && !m.value && m.n == 2 &&
          m.data[0] == 'X');
    SET("\\device\\Y");
    m.op = PathDetails;
    CHECK(file_object_name(&m, STACK, 1) == NtBadPath);
    m.op = OpenDisk;
    save(STACK + 8, 8, FirstFile);
    CHECK(file_object_name(&m, STACK, 1) == NtUnsupported);
    save(STACK + 8, 8, 0);
    CHECK(!file_object_name(&m, STACK, 1) && m.op == NativeDeviceOpen && m.value == 1 && m.n == 2 &&
          m.data[0] == 'Y');
    m.op = OpenDisk;
    SET("\\Device\\A\0B");
    CHECK(file_object_name(&m, STACK, 1) == NtBadPath);
    SET("\\??\\..");
    CHECK(file_object_name(&m, STACK, 1) == NtBadPath);
    SET("\\DosDevices\\a\\b");
    CHECK(file_object_name(&m, STACK, 1) == NtBadPath);
    SET("\\??\\C:\\Inchiki\\A");
    CHECK(!file_object_name(&m, STACK, 1) && m.op == OpenDisk && !m.value && m.n == 2);
    u16 device[PnpUnits + 1];
    pnp_name(&(ComGuid){.data = {1, 2, 3, 4}}, 1, device);
    setup(device, PnpBytes);
    CHECK(file_object_name(&m, STACK, 1) == NtBadPath);
    pnp_mode = 1;
    CHECK(native_name(&m, STACK) == NtBadPath);
    CHECK(!file_object_name(&m, STACK, 1) && m.op == NativeDeviceOpen && !m.value &&
          m.n == PnpBytes - 8 && pnp_equal(m.data, device + 4, m.n / 2));
    m.op = OpenDisk;
    setup(device, PnpBytes - 2);
    CHECK(file_object_name(&m, STACK, 1) == NtBadPath);
    quit(0);
}

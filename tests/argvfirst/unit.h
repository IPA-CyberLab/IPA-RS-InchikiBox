#include "../../src/argv.h"
static void test_argv(void) {
    GuestImage image = {.path = u"C:\\Path With Spaces\\x.exe", .length = 25};
    CHECK(sizeof u"C:\\Path With Spaces\\x.exe" / 2 == image.length + 1u);
    save(NAME, 2, 0);
    u64 argv = command_vector(NAME, VALUE, &image);
    CHECK(argv && load(VALUE, 4) == 1 && !load(argv + 8, 8) && load(argv, 8) == argv + 16);
    CHECK(load(argv + 16 + 48, 2) == 'e' && load(argv + 16 + 50, 2) == 0);
    CHECK(!heap_api(ApiLocalFree, (u64[]){argv}));
    CHECK(!command_vector(NAME, 0, &image) && last_error == 87);
    CHECK(!command_vector(0, VALUE, &image) && last_error == 87);
    const u16 line[] = u"\"program name\" \t\"\" 末";
    memcpy(access_at(NAME, sizeof line, W), line, sizeof line);
    argv = command_vector(NAME, NAME, &image);
    CHECK(argv && load(NAME, 4) == 3 && !load(argv + 24, 8));
    CHECK(load(load(argv, 8), 2) == 'p' && !load(load(argv + 8, 8), 2) &&
          load(load(argv + 16, 8), 2) == 0x672b);
    CHECK(!heap_api(ApiLocalFree, (u64[]){argv}));
    // Maximum delimiter density and the limit without a terminator.
    Block *source = allocate(ArgumentLimit * 2, PlainHeap);
    CHECK(source);
    u64 ptr = address_of(source);
    u8 *out = access_at(ptr, ArgumentLimit * 2, W);
    for (unsigned i = 0; i < ArgumentLimit; ++i)
        encode(out + 2 * i, 2, (i & 1) ? 'x' : ' ');
    CHECK(!command_vector(ptr, VALUE, &image) && last_error == 206);
    encode(out + 2 * (ArgumentLimit - 1), 2, 0);
    argv = command_vector(ptr, VALUE, &image);
    CHECK(argv && load(VALUE, 4) == 16384 && !load(argv + 8 * 16384, 8));
    CHECK(!load(load(argv, 8), 2) && load(load(argv + 8 * 16383, 8), 4) == 'x');
    CHECK(!heap_api(ApiLocalFree, (u64[]){argv}));
    discard(by_handle(ptr));
}

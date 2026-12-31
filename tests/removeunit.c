// Synthetic volume only. Application identities and package bytes are
// independent of array position. No backing file is opened by this test.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
static _Noreturn void fail(const char *s, u64 value) {
    say(s);
    hex(value);
    quit(254);
}
#define CHECK(expr)                                                                                \
    do {                                                                                           \
        if (!(expr))                                                                               \
            quit(__LINE__);                                                                        \
    } while (0)
void boot(void) {
    u64 base = 0x100000080ul;
    file_count = 5;
    last_file_index = base + 3;
    archive_capacity = 4 << 20;
    archive_used = 2048;
    files[0] = (MemoryFile){.identity = base - 1, .name = {u"Existing"}, .directory = 1};
    files[1] =
        (MemoryFile){.identity = base + 2, .name = product_cache, .archive = 513, .length = 1536};
    files[2] =
        (MemoryFile){.identity = base + 1, .name = {u"Existing\\App"}, .archive = 1, .length = 512};
    files[3] = (MemoryFile){.identity = base, .name = {u"Installer"}, .directory = 1};
    files[4] = (MemoryFile){.identity = base + 3, .name = {u"Existing\\Note"}};
    saved_product.fields[ProductId] = (Name){u"{11111111-1111-4111-8111-111111111111}"};
    application_files = (ApplicationFiles){base, 3, 1};
    CHECK(application_files_valid());
    CHECK(application_index(files) < 0 && application_index(files + 4) < 0);
    CHECK(application_index(files + 2) == 1);
    CHECK(application_occupied(files) && application_occupied(files + 3));
    CHECK(!inspect_allowed(&(Message){.op = RemoveApplication}));
    CHECK(remove_application(0, &(Message){.op = RemoveApplication}) == 1625);
    u8 record[OwnershipBytes + 2] = {0x41};
    record[OwnershipBytes + 1] = 0x42;
    save_application_files(record + 1);
    CHECK(record[0] == 0x41 && record[OwnershipBytes + 1] == 0x42);
    application_files = (ApplicationFiles){0};
    load_application_files(record + 1);
    restore_application_files(0);
    CHECK(application_files.first == base && application_files.count == 3 &&
          application_files.folders == 1);
    // Only the exact set of directories and the two archived file IDs works.
    for (unsigned mask = 0; mask < 32; ++mask) {
        application_files.folders = mask;
        CHECK(application_files_valid() == (mask == 1));
    }
    application_files.folders = 1;
    files[3].identity = base + 4;
    ++last_file_index;
    CHECK(application_files_valid() && application_index(files + 3) < 0);
    files[2].pending = 1;
    CHECK(!application_files_valid());
    files[2].pending = 0;
    files[2].archive = 0;
    CHECK(!application_files_valid());
    files[2].archive = 1;
    files[2].identity = base + 2;
    CHECK(!application_files_valid());
    files[2].identity = base + 1;
    files[4].archive = 1;
    CHECK(!application_files_valid());
    files[4].archive = 0;
    saved_service.bound = 1;
    CHECK(!application_files_valid());
    saved_service.bound = 0;
    CHECK(application_files_valid());
    application_files.count = 0xffffffff;
    CHECK(!application_files_valid());
    application_files = (ApplicationFiles){~0ul - 1, 3, 1};
    last_file_index = ~0ul;
    CHECK(!application_files_valid());
    quit(0);
}

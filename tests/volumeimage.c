#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/session.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
static void package_cases(void) {
    static const u8 data[5][3] = {{0x4d, 0x5a, 5}, {5, 6, 7}, {8, 9, 10}, {1, 1, 1}, {1, 2, 1}};
    _Static_assert(LibraryLimit == 4, "exercise every library slot");
    approved_library_count[0] = LibraryLimit;
    CHECK(pin_image(Clients) == 5 && !image_approval(Clients, 0));
    for (unsigned i = 0; i <= LibraryLimit; ++i) {
        Approval *a = i ? &approved_libraries[0][i - 1] : &approved[0];
        *a = (Approval){.name = {u"App\\a"}, .reference = data[i], .bytes = 3};
        a->name.ch[4] += i;
        MemoryFile *file = &files[file_count++];
        *file = (MemoryFile){.name = a->name};
        CHECK(resize_contents(file, 3));
        memcpy(file->bytes, data[i], 3);
    }
    // Compaction moves the final image to a different slot. Checks may
    // never depend on a MemoryFile address retained across requests.
    unsigned offset = file_count - LibraryLimit - 1;
    CHECK(offset);
    MemoryFile *last = files + file_count - 1;
    last->bytes[2] ^= 1;
    CHECK(pin_image(0) == 193);
    for (unsigned i = offset; i < file_count; i++)
        CHECK(!files[i].image_owners);
    last->bytes[2] ^= 1;
    Approval saved = approved_libraries[0][3];
    approved_libraries[0][3] = approved_libraries[0][0];
    CHECK(pin_image(0) == 32 && !files[offset].image_owners);
    approved_libraries[0][3] = saved;
    CHECK(!pin_image(0));
    CHECK(last->image_owners == 1 && disk_denies(last, 2) && disk_denies(last, 4));
    CHECK(!disk_denies(last, 1));
    remove_disk(&files[0]);
    CHECK(files[0].image_owners == 1 && pin_image(0) == 32);
    Message m = {.op = ReadImage, .n = 3, .a = ~0u};
    read_image(0, &m);
    CHECK(m.error == 5 && !m.n && !m.value);
    m = (Message){.op = ReadImage, .n = 3, .a = LibraryLimit};
    read_image(1, &m);
    CHECK(m.error == 5 && !m.n && !m.value);
    m = (Message){.op = ReadImage, .n = 2, .a = LibraryLimit};
    read_image(0, &m);
    CHECK(m.error == 5 && !m.n && !m.value);
    for (unsigned i = LibraryLimit + 1; i--;) {
        m = (Message){.op = ReadImage, .n = 3, .a = i};
        read_image(0, &m);
        CHECK(!m.error && m.n == 3 && m.value);
        for (unsigned j = 0; j < 3; ++j)
            CHECK(transfer_bytes[j] == data[i][j]);
        read_image(0, &m);
        CHECK(m.error == 5 && !m.n && !m.value);
    }
    release_all(0);
    for (unsigned i = 0; i < file_count; ++i)
        CHECK(!files[i].image_owners);
}
static u8 immutable[] = {7, 8, 9};
static u32 fetch_archive(const MemoryFile *f, unsigned at, u8 *dest, unsigned n) {
    CHECK(f->archive == 1 && !at && n == sizeof(immutable));
    memcpy(dest, immutable, n);
    return 0;
}
static void installed_service(void) {
    static const u8 known[] = {7, 8, 9};
    file_count = 1;
    Approval a = {.name = {u"GuestApp\\job.exe"}, .reference = known, .bytes = sizeof(known)};
    approved[0] = approved[1] = a;
    files[0] = (MemoryFile){.archive = 1, .name = a.name, .length = sizeof(known)};
    CHECK(pin_image(1) == 193);
    read_archive = fetch_archive;
    CHECK(pin_image(1) == 193);
    boot_from_volume = 1;
    CHECK(pin_image(0) == 193);
    immutable[1] = 0;
    CHECK(pin_image(1) == 193 && !files[0].image_owners);
    immutable[1] = 8;
    CHECK(!pin_image(1));
    // Even if backing bytes change between pin and delivery, no
    // unapproved image can reach the worker.
    immutable[2] = 1;
    Message m = {.op = ReadImage, .n = sizeof(known)};
    read_image(1, &m);
    CHECK(!m.n && !m.value && m.error == 193);
    immutable[2] = 9;
    m = (Message){.op = ReadImage, .n = sizeof(known)};
    read_image(1, &m);
    CHECK(m.n == sizeof(known) && m.value == 1 && transfer_bytes[2] == 9);
    read_image(1, &m);
    CHECK(m.error == 5 && !m.n && !m.value);
    files[0] = (MemoryFile){0};
    approved[0] = approved[1] = (Approval){0};
    file_count = boot_from_volume = 0;
    read_archive = 0;
}
void boot(void) {
    installed_service();
    static const u8 known[] = {1, 2, 3};
    approved[1].name.ch[0] = 'a';
    approved[1].reference = known;
    approved[1].bytes = sizeof known;
    CHECK(pin_image(0) == 5 && pin_image(1) == 2);
    file_count = 2;
    files[0].name.ch[0] = 'z';
    files[1] = (MemoryFile){.name = approved[1].name};
    CHECK(resize_contents(files + 1, 3));
    encode(files[1].bytes, 3, 0x040201);
    CHECK(pin_image(1) == 193);
    files[1].bytes[2] = 3;
    Message open = {.op = OpenDisk, .n = 2, .data = {'a'}, .a = 2, .b = 7, .c = 3};
    object_request(0, &open);
    CHECK(lookup(0, open.value) && pin_image(1) == 32);
    release(lookup(0, open.value));
    CHECK(!pin_image(1));
    remove_disk(&files[0]);
    CHECK(file_count == 1 && files[0].image_owners == 2);
    Message remove = {.op = DeleteDisk, .n = 2, .data = {'a'}};
    CHECK(disk_path_operation(&remove) == 32);
    Message write = {.op = OpenDisk, .n = 2, .data = {'a'}, .a = 2, .c = 2};
    object_request(0, &write);
    CHECK(write.error == 32 && files[0].length == 3);
    Message copy = {.op = CopyDisk, .n = 4, .a = 2, .data = {'a', 0, 'b', 0}};
    CHECK(!disk_path_operation(&copy) && file_count == 2 && !files[1].image_owners);
    Message load = {.op = ReadImage, .n = FileBytes};
    read_image(0, &load);
    CHECK(load.error == 5 && !load.n);
    load = (Message){.op = ReadImage, .n = FileBytes};
    read_image(1, &load);
    CHECK(load.value && load.n == 3 && transfer_bytes[2] == 3);
    read_image(1, &load);
    CHECK(load.error == 5 && !load.n);
    // Same name and size do not authorize a second process. Its own
    // complete reference must match before its bit can protect the file.
    approved[2] = approved[1];
    approved[2].consumed = 0;
    CHECK(!share_installed && pin_image(2) == 32 && files[0].image_owners == 2);
    share_installed = 1;
    approved[2].reference = (const u8[]){1, 2, 4};
    CHECK(pin_image(2) == 193 && files[0].image_owners == 2);
    approved[2].reference = known;
    approved[3] = approved[2];
    CHECK(!pin_image(2) && !pin_image(3) && files[0].image_owners == 14);
    release_all(1);
    CHECK(files[0].image_owners == 12 && disk_path_operation(&remove) == 32);
    CHECK(!approved[2].consumed && !approved[3].consumed);
    load = (Message){.op = ReadImage, .n = FileBytes};
    read_image(3, &load);
    CHECK(load.value && load.n == 3 && transfer_bytes[2] == 3);
    CHECK(!approved[2].consumed && approved[3].consumed);
    read_image(3, &load);
    CHECK(!load.value && load.error == 5);
    release_all(3);
    CHECK(files[0].image_owners == 4 && disk_path_operation(&remove) == 32);
    load = (Message){.op = ReadImage, .n = FileBytes};
    read_image(2, &load);
    CHECK(load.value && load.n == 3 && transfer_bytes[2] == 3);
    release_all(2);
    CHECK(!disk_path_operation(&remove));
    package_cases();
    quit(0);
}

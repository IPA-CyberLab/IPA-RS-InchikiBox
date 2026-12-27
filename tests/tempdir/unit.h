// Freeze time at the low-word wraparound. Both virtual clients must go
// through the real broker's CREATE_NEW path, including on a collision.
static unsigned temp_worker, temp_opens, temp_closes;
static u64 rpc(Message *request) {
    if (request->op == OpenDisk) {
        ++temp_opens;
        CHECK(request->c == 1 && !request->b && !request->inherit);
    } else if (request->op != AttributesDisk) {
        CHECK(request->op == CloseObject);
        ++temp_closes;
    }
    request->error = last_error;
    object_request(temp_worker, request);
    last_error = request->error;
    return request->value;
}
static u64 wall_ticks(int local) {
    CHECK(!local);
    return 0x12233445566fffful;
}
#include "../../src/location.h"
#include "../../src/temporary.h"
#define SET(addr, str) memcpy(access_at(addr, sizeof(str), W), str, sizeof(str))
#define TEMPFILE(id, out) temporary_api(ApiGetTempFileNameW, (u64[]){NAME, VALUE, id, out})
static void test_temporary(void) {
    arm = 0;
    const u16 empty[] = {0, 0};
    install_environment((const u8 *)empty, sizeof empty);
    CHECK(temp_directory(1, 64, OUTPUT) == 11 && load(OUTPUT + 6, 2) == 'W');
    INVOKE_KEY(u"TMP", u"C:\\Inchiki\\日本");
    CHECK(temp_directory(1, 0, 0) == 15 && temp_directory(0, 0, 0) == 17);
    CHECK(temp_directory(0, 17, OUTPUT) == 16 && load(OUTPUT + 11, 4) == 0x7b96fa93);
    CHECK(load(OUTPUT + 15, 2) == '\\');
    INVOKE_KEY(u"TMP", u"..\\outside");
    CHECK(!temp_directory(1, 64, OUTPUT) && last_error == 5);
    INVOKE_KEY(u"TMP", u"D:\\folder");
    CHECK(!temp_directory(1, 64, OUTPUT) && last_error == 15);
    SET(NAME, u".");
    SET(VALUE, u"abcde");
    last_error = 321;
    CHECK(TEMPFILE(0, OUTPUT) == 65535 && !last_error);
    CHECK(file_count == 1 && same_disk_name(&files[0].name, &(Name){u"abcFFFF.tmp"}));
    CHECK(!disk_open(&files[0]) && !files[0].length);
    temp_worker = 1;
    CHECK(TEMPFILE(0, OUTPUT) == 1);
    CHECK(file_count == 2 && same_disk_name(&files[1].name, &(Name){u"abc1.tmp"}));
    CHECK(!disk_open(&files[1]) && !files[1].length);
    CHECK(temp_opens == 3 && temp_closes == 2);
    SET(NAME, u"abc1.tmp");
    CHECK(!TEMPFILE(1, OUTPUT) && last_error == 267);
    SET(NAME, u"missing");
    CHECK(!TEMPFILE(0, OUTPUT) && last_error == 267);
    SET(NAME, u".");
    last_error = 4321;
    CHECK(TEMPFILE(0x12340002, OUTPUT) == 2 && last_error == 4321);
    // A preselected ID only formats the name. Include an aliased output.
    CHECK(TEMPFILE(1, NAME) == 1 && load(NAME, 4) == 0x005c002e);
    CHECK(!TEMPFILE(1, 0) && last_error == 87);
    SET(NAME, u"..\\other");
    CHECK(!TEMPFILE(0, OUTPUT) && last_error == 5);
    SET(NAME, u".");
    SET(VALUE, u"../");
    CHECK(!TEMPFILE(0, OUTPUT) && last_error == 123);
    SET(VALUE, u"abc");
    for (unsigned i = 0; i < 247; ++i)
        save(NAME + i * 2, 2, 's');
    save(NAME + 494, 2, 0);
    save(OUTPUT, 2, 0x7711);
    CHECK(!TEMPFILE(0, OUTPUT) && last_error == 111 && load(OUTPUT, 2) == 0x7711);
    CHECK(temp_opens == 3 && temp_closes == 2 && file_count == 2);
    SET(NAME, u".");
    for (unsigned i = 2; i < FileCount; ++i) {
        CHECK(TEMPFILE(0, OUTPUT) == i);
        CHECK(!disk_open(&files[i]));
    }
    CHECK(!TEMPFILE(0, OUTPUT) && last_error == 112);
    CHECK(temp_closes == FileCount && file_count == FileCount);
}
#undef TEMPFILE
#undef SET

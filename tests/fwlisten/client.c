#include "pair.h"
static void await_entry(U length) {
    CHECK(ReadDirectoryChangesW(file, bytes, sizeof bytes, 0, Files, 0, &get, 0), 77);
    CHECK(SetEvent(turn), 78);
    CHECK(GetQueuedCompletionStatus(port, &size, &key, &item, 4000), 79);
    CHECK(size == length && key == Key && item == &get && get.bytes == length && !get.status, 80);
}
static void verify(U i, U next, U action, U name) {
    CHECK(bytes[i] == next && bytes[i + 1] == action, 81);
    if (name == 1) {
        CHECK(bytes[i + 2] == 2 && (bytes[i + 3] & 65535) == 0x7a7a, 82);
    } else {
        CHECK(bytes[i + 2] == 4 && bytes[i + 3] == 0x4fe17740u, 83);
    }
}
void start(void) {
    begin_pair();
    CHECK(CreateDirectoryW(ROOT, 0), 84);
    file = dir(ROOT, 1);
    attach(file, Key);
    for (U i = 0; i < Cycles; i++) {
        await_entry(14);
        verify(0, 0, 1, 1);
        await_entry(32);
        verify(0, 16, 4, 1);
        verify(4, 0, 5, 2);
        H h = CreateFileW(B, 0x80000000u, 1, 0, 3, 128, 0);
        CHECK(h != (H)~0ull, 85);
        U n = 0;
        CHECK(ReadFile(h, &card, sizeof card, &n, 0) && n == sizeof card && card.serial == i, 86);
        drop(h);
        await_entry(16);
        verify(0, 0, 2, 2);
        CHECK(WriteFile(GetStdHandle(-11), card.token, sizeof card.token, &n, 0) &&
                  n == sizeof card.token,
              87);
    }
    drop(turn);
    drop(file);
    drop(port);
    CHECK(RemoveDirectoryW(ROOT), 88);
    ExitProcess(0);
}

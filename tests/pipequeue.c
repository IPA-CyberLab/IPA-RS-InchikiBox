#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/session.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
static Message named(u32 op) {
    Message m = {.op = op, .a = 3, .c = op == NewPipe ? 1 : 3};
    const char *path = "\\\\.\\pipe\\A";
    while (*path) {
        m.data[m.n] = *path++;
        m.n += 2;
    }
    if (op == NewPipe)
        m.n += 4;
    return m;
}
static Message run(unsigned owner, Message m) {
    object_request(owner, &m);
    return m;
}
static Message cmd(unsigned owner, u32 op, u32 h, u32 n) {
    return run(owner, (Message){.op = op, .value = h, .n = n});
}
#include "pendingpipe.h"
void boot(void) {
    static PipeStore store;
    pipe_store = &store;
    Message m = named(AwaitPipe);
    CHECK(run(1, m).error == 2);
    m = named(NewPipe);
    m.b = PipeReadMessage;
    CHECK(run(0, m).error == 87);
    m.b = PipeMessage | PipeReadMessage;
    m.data[0] = 'X';
    CHECK(run(0, m).error == 123);
    m.data[0] = '\\';
    u32 server = run(0, m).value;
    CHECK(server == FirstFile && run(0, m).error == 231);
    m.a |= 0x80000;
    CHECK(run(0, m).error == 5);
    CHECK(cmd(0, ListenPipe, server, 0).a == PipeDeferred);
    CHECK(!pipe_resume(0, 0, 0));
    u32 client = run(1, named(OpenDisk)).value;
    CHECK(client == FirstFile && pipe_resume(0, 0, 0));
    CHECK(cmd(0, ListenPipe, server, 0).value == 1);
    CHECK(cmd(0, ListenPipe, server, 0).error == 535);
    CHECK(cmd(1, ListenPipe, client, 0).error == 5);
    CHECK(cmd(1, ReadDisk, client, 3).a == PipeDeferred);
    CHECK(cmd(0, WriteDisk, server, 2).n == 2);
    CHECK(cmd(0, WriteDisk, server, 3).n == 3);
    CHECK(pipe_resume(1, 0, 0));
    CHECK(cmd(1, ReadDisk, client, 3).n == 3);
    m = cmd(1, PipePeek, client, 1);
    CHECK(m.n == 1 && m.a == 2 && m.b == 1);
    CHECK(cmd(0, FlushDisk, server, 0).a == PipeDeferred);
    CHECK(!pipe_resume(0, 0, 0));
    CHECK(cmd(1, ReadDisk, client, 5).n == 2);
    CHECK(pipe_resume(0, 0, 0) && cmd(0, FlushDisk, server, 0).value);
    CHECK(cmd(1, WriteDisk, client, FileBytes).value);
    CHECK(cmd(1, WriteDisk, client, 2).a == PipeDeferred);
    CHECK(cmd(0, ReadDisk, server, 1).error == 234);
    CHECK(!pipe_resume(1, 0, 0));
    CHECK(cmd(0, ReadDisk, server, 1).error == 234);
    CHECK(pipe_resume(1, 0, 0) && cmd(1, WriteDisk, client, 2).n == 2);
    CHECK(cmd(0, ReadDisk, server, FileBytes).n == FileBytes - 2);
    CHECK(cmd(0, ReadDisk, server, 2).n == 2);
    CHECK(run(1, (Message){.op = PipeMode, .a = 3, .value = client}).value);
    CHECK(cmd(1, ReadDisk, client, 1).error == 232);
    u64 alias = cmd(1, CopyHandle, client, 0).value;
    CHECK(alias && alias != client && lookup(1, client)->pipe->refs[1] == 2);
    CHECK(cmd(0, DisconnectPipe, server, 0).value);
    CHECK(cmd(1, ReadDisk, client, 1).error == 233);
    CHECK(cmd(1, ReadDisk, alias, 1).error == 233 && cmd(1, CopyHandle, alias, 0).error == 50);
    CHECK(cmd(0, ListenPipe, server, 0).a == PipeDeferred);
    u32 next = run(1, named(OpenDisk)).value;
    CHECK(next != client && next != ~0u);
    CHECK(pipe_resume(0, 0, 0) && cmd(0, ListenPipe, server, 0).value);
    CHECK(cmd(1, CloseObject, client, 0).value);
    CHECK(cmd(1, CloseObject, alias, 0).value);
    CHECK(cmd(1, WriteDisk, next, 1).value);
    CHECK(cmd(1, CloseObject, next, 0).value);
    CHECK(cmd(0, ReadDisk, server, 2).n == 1 && cmd(0, ReadDisk, server, 1).error == 109);
    CHECK(cmd(0, CloseObject, server, 0).value);
    CHECK(run(1, named(OpenDisk)).error == 2);
    CHECK(pipe_resume(1, 0, 0) == -1);
    pending_pipe_tests();
    pending_write_tests();
    native_packet_tests();
    quit(0);
}

#include "../services/winsvc.h"
#include "pipe.h"
void start(void) {
    H manager = OpenSCManagerW(0, 0, 1);
    H service = OpenServiceW(manager, NAME, 4);
    Process info;
    D n = 0, server = 0, me = 0;
    CHECK(manager && service && QueryServiceStatusEx(service, 0, &info, sizeof info, &n), 61);
    CHECK(info.status.state == 4 && info.pid, 62);
    CHECK(CloseServiceHandle(service) && CloseServiceHandle(manager), 63);
    CHECK(CreateNamedPipeW(LOCAL_PATH, 3, 8, 1, 64, 64, 500, 0) == BAD &&
          GetLastError() == 5, 64);
    CHECK(WaitNamedPipeW(LOCAL_PATH, 1500), 65);
    H pipe = CreateFileW(L"\\\\.\\PIPE\\protectedprefix\\administrators\\iboxtest-f64a19d5\\CTRL",
                         0xc0000000, 0, 0, 3, 0, 0);
    CHECK(pipe != BAD && GetNamedPipeServerProcessId(pipe, &server) &&
          server == info.pid && server != GetCurrentProcessId(), 66);
    unsigned char input[16], out[16];
    read_bytes(GetStdHandle(-10), input, sizeof input);
    send_bytes(pipe, input, 5);
    send_bytes(pipe, input + 5, 11);
    read_bytes(pipe, &me, 4);
    CHECK(me == GetCurrentProcessId(), 67);
    read_bytes(pipe, out, sizeof out);
    for (D i = 0; i < 16; ++i)
        CHECK(out[15 - i] == input[i], 68);
    send_bytes(pipe, "7", 1);
    CHECK(CloseHandle(pipe), 69);
    mark('C');
    send_bytes(GetStdHandle(-11), out, sizeof out);
    ExitProcess(0);
}

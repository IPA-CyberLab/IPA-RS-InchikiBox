// This DLL executes inside the session's own installer service. Every
// lookup has a positive control in this session, as well as a peer name.
#include "api.h"
#define ACTION __declspec(dllexport) D __stdcall
#define VERIFY(expr)                                                                               \
    do {                                                                                           \
        if (!(expr))                                                                               \
            return 1603;                                                                           \
    } while (0)
static D attached;
static D *volatile anchor = &attached;
int __stdcall DllMain(void *base, D reason, void *reserved) {
    (void)reserved;
    if (!base || anchor != &attached)
        return 0;
    if (reason == 1)
        attached = 1;
    else if (!reason)
        attached = 0;
    return 1;
}
static int by_name(B id, int owner) {
    H map = OpenFileMappingW(4, 0, tag_name(id, 'M'));
    if (owner ? !map || !CloseHandle(map) : map || GetLastError() != 2)
        return 0;
    H timer = OpenWaitableTimerW(0x100000, 0, tag_name(id, 'T'));
    if (owner ? !timer || !CloseHandle(timer) : timer || GetLastError() != 2)
        return 0;
    return 1;
}
ACTION Validate(D session) {
    VERIFY(attached == 1);
    H map = OpenFileMappingW(6, 0, L"IB_Scope_Channel");
    VERIFY(map);
    volatile B *channel = MapViewOfFile(map, 6, 0, 0, 4096);
    VERIFY(channel);
    B id = channel[0], other = channel[1];
    VERIFY(valid_id(id) && other == adjacent(id) && by_name(id, 1) && by_name(other, 0));
    H f = CreateFileW(tag_name(other, 'F'), 0x80000000, 1, 0, 3, 0x80, 0);
    VERIFY(f == (H)BAD && GetLastError() == 2);
    f = CreateFileW(tag_name(id, 'F'), 0x80000000, 1, 0, 3, 0x80, 0);
    char tag[TagBytes];
    D count = 0;
    VERIFY(f != (H)BAD && ReadFile(f, tag, TagBytes, &count, 0) && count == TagBytes &&
           CloseHandle(f));
    for (D i = 0; i < TagBytes; i++)
        VERIFY(tag[i] == channel[i + 2]);
    Data data;
    VERIFY(!WSAStartup(0x202, &data));
    S fd = socket(2, 2, 17);
    VERIFY(fd != BAD);
    Addr dst = local(CommonPort);
    VERIFY(sendto(fd, tag, TagBytes, 0, &dst, 16) == TagBytes);
    // This port is bound only in an adjacent live session. It must look
    // like an unbound UDP port to the sender and never reach the peer.
    dst.port = htons(PrivatePort + other - 'A');
    VERIFY(sendto(fd, tag, TagBytes, 0, &dst, 16) == TagBytes);
    dst.ip = htonl(0xc0000201);
    VERIFY(sendto(fd, tag, TagBytes, 0, &dst, 16) == -1 && WSAGetLastError() == 10013);
    VERIFY(!closesocket(fd) && !WSACleanup());
    channel[10] = id;
    VERIFY(UnmapViewOfFile((const void *)channel) && CloseHandle(map));
    return MsiSetPropertyW(session, L"CHECKED", L"Y");
}
ACTION Finish(D session) {
    W text[8];
    D count = 8;
    VERIFY(attached == 1 && !MsiGetPropertyW(session, L"CHECKED", text, &count) && count == 1 &&
           text[0] == 'Y');
    H map = OpenFileMappingW(6, 0, L"IB_Scope_Channel");
    VERIFY(map);
    volatile B *channel = MapViewOfFile(map, 6, 0, 0, 4096);
    VERIFY(channel && valid_id(channel[0]) && channel[10] == channel[0] && !channel[11]);
    channel[11] = adjacent(channel[0]);
    VERIFY(UnmapViewOfFile((const void *)channel) && CloseHandle(map));
    return MsiSetPropertyW(session, L"VERIFIED", text);
}

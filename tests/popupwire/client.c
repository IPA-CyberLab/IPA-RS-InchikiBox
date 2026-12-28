// The receiver deliberately delays pumping until the first call times out.
// Neither side knows the other process's architecture.
#include "../popupview/api.h"
API Q CreateEventW(void *, int, int, const W *);
API D WaitForSingleObject(Q, D);
API int SetEvent(Q);
API int GetMessageW(void *, Q, D, D);
API int PostMessageW(Q, D, Q, Q);
API Q FindWindowW(const W *, const W *);
enum { Finish = 0x8004 };
static const W title[] = L"InchikiTimedReceiver";
static D visits, calls;
static const Q value = 0x719288a771230045ULL;
static int check_peer(Q h, Q target) {
    CHECK(h == target, 3);
    ++visits;
    return 1;
}
static Q receive(Q h, D m, Q w, Q l) {
    if (m == Probe || m == Zero) {
        CHECK(w == value && l == calls + 1, 4);
        ++calls;
        return m == Probe ? w + l : 0;
    }
    return DefWindowProcW(h, m, w, l);
}
void start(void) {
    Q ready = CreateEventW(0, 0, 0, L"WindowReady");
    Q resume = CreateEventW(0, 0, 0, L"WindowResume");
    CHECK(ready && resume, 5);
    if (private_profile()) {
        Q h = create_popup(title, receive);
        CHECK(SetEvent(ready) && !WaitForSingleObject(resume, 5000), 6);
        Q message[6] = {0};
        CHECK(GetMessageW(message, 0, Finish, Finish) > 0, 7);
        CHECK(message[0] == h && (D)message[1] == Finish && calls == 2, 8);
        CHECK(DestroyWindow(h), 9);
    } else {
        CHECK(!WaitForSingleObject(ready, 5000), 10);
        Q h = FindWindowW(title, 0), result = 999;
        CHECK(h && EnumWindows(check_peer, h) && visits == 1, 11);
        CHECK(!SendMessageTimeoutW(h, Probe, 0, 0, 1, 20, &result), 12);
        CHECK(GetLastError() == 1460 && result == 999, 13);
        CHECK(SetEvent(resume), 14);
        CHECK(SendMessageTimeoutW(h, Probe, value, 1, 1, 4000, &result) && result == value + 1, 15);
        CHECK(SendMessageTimeoutW(h, Zero, value, 2, 0x21, 4000, &result) && !result, 16);
        CHECK(!SendMessageTimeoutW(h, Probe, value, 3, 1, 5001, 0) && GetLastError() == 50, 17);
        CHECK(PostMessageW(h, Finish, 0, 0), 18);
    }
    CHECK(CloseHandle(ready) && CloseHandle(resume), 19);
    ExitProcess(0);
}

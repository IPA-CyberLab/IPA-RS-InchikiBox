// Read-only SCM client. A successful status query and a completed round
// trip are separate observations. No guest clock or PID enters a snapshot.
#include "../appdesk/api.h"
#include "../scbeacon/events.h"
typedef struct {
    U type, state, accepted, code, specific, checkpoint, hint, pid, flags;
} Status;
_Static_assert(sizeof(Status) == 36, "SERVICE_STATUS_PROCESS");
API H OpenSCManagerW(const W *, const W *, U);
API H OpenServiceW(H, const W *, U);
API int QueryServiceStatusEx(H, U, void *, U, U *);
API int CloseServiceHandle(H);
API H OpenEventW(U, int, const W *);
API U ExtractIconExW(const W *, int, H *, H *, U);
API int DrawIconEx(H, int, int, H, int, int, U, H, U);
API int DestroyIcon(H);
static const W name[] = L"IBoxTest-F64A19D5";
static H manager, service, request, response, icon;
static Status sample;
static U hits;
static int details, answered, failed;
enum {
    Left = 238,
    Top = 26,
    Width = 548,
    Height = 332,
    Inspect = 1,
    Probe,
    Ink = 0x152a45,
    Blue = 0x1e528a,
    Good = 0x0e6955,
    Quiet = 0x506478,
    Bad = 0xb03327,
    Light = 0xf0f5fa
};
static void poll_status(int test) {
    U bytes;
    CHECK(QueryServiceStatusEx(service, 0, &sample, sizeof sample, &bytes), 22);
    CHECK(sample.type == 16 && (sample.state != 4 || sample.pid), 23);
    if (test && !failed) {
        answered = 0;
        // Only one outstanding request. After a timeout an unmatched late
        // answer must never be attributed to another request.
        if (sample.state == 4 && WaitForSingleObject(response, 0) == 258 && SetEvent(request) &&
            WaitForSingleObject(response, 2000) == 0) {
            ++hits;
            answered = 1;
        } else
            failed = 1;
    }
}
static void value(H dc, int x, int y, U number, U color) {
    W buf[11] = {0};
    unsigned start = 10;
    do {
        buf[--start] = '0' + number % 10;
        number /= 10;
    } while (number);
    text(dc, x, y, buf + start, color);
}
static int button(int x, int y) {
    if (contains(x, y, 24, 245, 208, 36))
        return Inspect;
    if (contains(x, y, 300, 245, 208, 36))
        return Probe;
    return 0;
}
static void paint(H dc) {
    Rect r = area();
    block(dc, 0, 0, r.right, r.bottom, 0xffffff);
    block(dc, 0, 0, r.right, 70, Ink);
    CHECK(DrawIconEx(dc, 24, 19, icon, 32, 32, 0, 0, 3), 24);
    text(dc, 70, 15, L"サービスの状態", 0xffffff);
    text(dc, 70, 39, name, 0xbad7f1);
    text(dc, 380, 27, L"操作側   " ARCH, 0xe4effb);
    block(dc, 24, 87, 484, 134, Light);
    if (details) {
        text(dc, 48, 106, L"サービスの種類", Quiet);
        text(dc, 298, 106, sample.type == 16 ? L"独立プロセス" : L"その他", Ink);
        text(dc, 48, 146, L"停止要求", Quiet);
        text(dc, 298, 146, sample.accepted & 1 ? L"受付中" : L"受付停止", Ink);
        text(dc, 48, 186, L"終了コード", Quiet);
        value(dc, 298, 186, sample.code, Ink);
    } else {
        block(dc, 264, 107, 1, 94, 0xc9d7e4);
        text(dc, 46, 108, L"現在の状態", Quiet);
        U accent = sample.state == 4 ? Good : Bad;
        block(dc, 48, 150, 10, 10, accent);
        text(dc, 69, 147, sample.state == 4 ? L"実行中" : L"実行中ではありません", accent);
        text(dc, 46, 185, L"状態コード", Quiet);
        value(dc, 163, 185, sample.state, Ink);
        text(dc, 286, 108, L"プロセス間通信", Quiet);
        text(dc, 286, 147,
             failed     ? L"応答なし"
             : answered ? L"応答を確認"
                        : L"未確認",
             failed     ? Bad
             : answered ? Good
                        : Quiet);
        text(dc, 286, 185, L"応答回数", Quiet);
        value(dc, 393, 185, hits, Ink);
    }
    block(dc, 24, 245, 208, 36, pressed == Inspect ? 0xbad7f1 : 0xe2ecf6);
    text(dc, 64, 255, details ? L"概要に戻る  F2" : L"詳細を表示  F2", Blue);
    block(dc, 300, 245, 208, 36, pressed == Probe ? Ink : Blue);
    text(dc, 340, 255, L"応答を確認  F5", 0xffffff);
}
static void action(U which) {
    if (which == Inspect)
        details = !details;
    else if (which == Probe)
        details = 0;
    poll_status(which == Probe);
    refresh();
}
static Word procedure(H h, U event, Word w, Word l) {
    if (event == 16 || (event == 256 && w == 27)) {
        closing = 1;
        return 0;
    }
    if (!ready)
        return DefWindowProcW(h, event, w, l);
    if (event == 15) {
        Paint p;
        H dc = BeginPaint(h, &p);
        CHECK(dc && SetBkMode(dc, 1), 25);
        paint(dc);
        CHECK(EndPaint(h, &p), 26);
        return 0;
    }
    if (event == 256 && (w == 0x71 || w == 0x74 || w == 13)) {
        action(w == 0x71 ? Inspect : Probe);
        return 0;
    }
    if (event == 0x201 || event == 0x202) {
        int hit = button((short)l, (short)(l >> 16));
        if (event == 0x201 && hit) {
            pressed = hit;
            SetCapture(h);
            refresh();
        } else if (event == 0x202 && pressed) {
            int previous = pressed;
            pressed = 0;
            ReleaseCapture();
            if (hit == previous)
                action(hit);
            else
                refresh();
        }
        return 0;
    }
    return DefWindowProcW(h, event, w, l);
}
void start(void) {
    manager = OpenSCManagerW(0, 0, 1);
    CHECK(manager, 11);
    service = OpenServiceW(manager, name, 4);
    CHECK(service, 12);
    request = OpenEventW(2, 0, REQUEST);
    response = OpenEventW(0x100000, 0, RESPONSE);
    CHECK(request && response, 13);
    poll_status(0);
    CHECK(ExtractIconExW(L"C:\\Inchiki\\Installer\\Badge.exe", 0, &icon, 0, 1) == 1 && icon, 14);
    static Class c;
    c.instance = instance = GetModuleHandleW(0);
    c.name = L"Inchiki.ServicePanel";
    c.proc = procedure;
    CHECK(RegisterClassW(&c), 15);
    window = CreateWindowExW(0, c.name, L"サービスの確認", 0x00cf0000, Left, Top, Width, Height, 0,
                             0, instance, 0);
    CHECK(window, 16);
    ready = 1;
    ShowWindow(window, 5);
    refresh();
    while (!closing) {
        Message m;
        int rc = GetMessageW(&m, 0, 0, 0);
        CHECK(rc >= 0, 17);
        if (!rc)
            break;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    ready = 0;
    CHECK(DestroyWindow(window) && DestroyIcon(icon), 18);
    CHECK(CloseHandle(request) && CloseHandle(response), 19);
    CHECK(CloseServiceHandle(service) && CloseServiceHandle(manager), 20);
    ExitProcess(failed ? 21 : 0);
}

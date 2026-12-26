// Deterministic contract for the independent Japanese input method.
// Candidate ranking is specific to this IME, not a Microsoft IME oracle.
#include "../editor/windows.h"
API int ImmGetCompositionStringA(H, U, void *, U);
API U ImmGetCandidateListCountA(H, U *);
API U ImmGetCandidateListCountW(H, U *);
API U ImmGetCandidateListA(H, U, void *, U);
API U ImmGetCandidateListW(H, U, void *, U);
API int ImmGetConversionStatus(H, U *, U *);
API int ImmSetConversionStatus(H, U, U);
API int ImmNotifyIME(H, U, U, U);
API U ImmGetVirtualKey(H);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static H im;
static U opened, closed, changed, starts, ends, results, cancelled, mode_events, phase;
static void text(U field, const W *expected) {
    W out[70];
    U n = 0;
    while (expected[n])
        n++;
    CHECK(ImmGetCompositionStringW(im, field, 0, 0) == (int)(2 * n), 20);
    out[0] = out[n] = 0xcdef;
    CHECK(ImmGetCompositionStringW(im, field, out, 2 * n - 1) == -2 && out[0] == 0xcdef, 21);
    CHECK(ImmGetCompositionStringW(im, field, out, 2 * n) == (int)(2 * n) && out[n] == 0xcdef, 22);
    for (U i = 0; i < n; i++)
        CHECK(out[i] == expected[i], 23);
}
static void boundaries(U field, U a, U b, U c) {
    U out[4];
    CHECK(ImmGetCompositionStringW(im, field, out, sizeof out) == 16, 24);
    CHECK(!out[0] && out[1] == a && out[2] == b && out[3] == c, 25);
    CHECK(ImmGetCompositionStringA(im, field, out, sizeof out) == 16, 26);
    CHECK(!out[0] && out[1] == 2 * a && out[2] == 2 * b && out[3] == 2 * c, 27);
}
static void candidates(void) {
    U out[32], n;
    U size = ImmGetCandidateListCountW(im, &n);
    CHECK(n == 1 && size == 58 && ImmGetCandidateListW(im, 0, 0, 0) == size, 30);
    out[0] = 99;
    CHECK(!ImmGetCandidateListW(im, 0, out, size - 1) && out[0] == 99, 31);
    CHECK(!ImmGetCandidateListW(im, 1, out, sizeof out) && out[0] == 99, 32);
    CHECK(ImmGetCandidateListW(im, 0, out, sizeof out) == size && out[0] == size && out[1] == 1,
          33);
    CHECK(out[2] == 3 && !out[3] && !out[4] && out[5] == 3, 34);
    CHECK(out[6] == 36 && out[7] == 42 && out[8] == 50, 35);
    W *p = (W *)(out + 9);
    CHECK(p[0] == L'今' && p[1] == L'日' && !p[2] && p[3] == L'キ' && !p[6] && p[7] == L'き' &&
              !p[10],
          36);
    CHECK(ImmGetCandidateListCountA(im, &n) == 55 && n == 1, 37);
    CHECK(ImmGetCandidateListA(im, 0, out, sizeof out) == 55 && out[6] == 36 && out[7] == 41 &&
              out[8] == 48,
          38);
    unsigned char *q = (unsigned char *)(out + 9);
    CHECK(q[0] == 0x8d && q[1] == 0xa1 && q[2] == 0x93 && q[3] == 0xfa && !q[4], 39);
}
static void inspect(void) {
    CHECK(starts == 1 && !ends && opened == 1 && !closed, 40);
    text(8, L"今日は天気");
    text(1, L"きょうはてんき");
    boundaries(32, 2, 3, 5);
    boundaries(4, 3, 4, 7);
    unsigned char attr[20];
    CHECK(ImmGetCompositionStringW(im, 16, attr, 20) == 5 && attr[0] == 1 && attr[1] == 1 &&
              attr[2] == 2 && attr[4] == 2,
          41);
    CHECK(ImmGetCompositionStringA(im, 2, attr, 20) == 14 && attr[5] == 1 && attr[6] == 2 &&
              attr[13] == 2,
          42);
    CHECK(ImmGetCompositionStringW(im, 128, 0, 0) == 2 &&
              ImmGetCompositionStringA(im, 128, 0, 0) == 4,
          43);
    CHECK(ImmGetCompositionStringW(im, 256, 0, 0) == 0, 44);
    CHECK(ImmGetCompositionStringA(im, 8, attr, 20) == 10 && attr[0] == 0x8d && attr[3] == 0xfa,
          45);
    candidates();
    CHECK(!ImmNotifyIME(im, 0x12, 1, 0) && !ImmNotifyIME(im, 0x12, 0, 3), 46);
    CHECK(ImmNotifyIME(im, 0x12, 0, 1), 47);
    text(8, L"キョウは天気");
}
static void mode(U wanted) {
    U value = 99, sentence = 88;
    CHECK(ImmGetConversionStatus(im, &value, &sentence) && value == wanted && !sentence, 48);
}
static Word procedure(H w, U msg, Word key, Word detail) {
    if (msg == 0x282) {
        if (key == 5)
            opened++;
        if (key == 3)
            changed++;
        if (key == 4)
            closed++;
        if (key == 6)
            mode_events++;
        if (key >= 3 && key <= 5)
            CHECK(detail == 1, 49);
        return 0;
    }
    if (msg == 0x10d) {
        starts++;
        return 0;
    }
    if (msg == 0x10e) {
        ends++;
        return 0;
    }
    if (msg == 0x10f) {
        if (detail & 0x800) {
            results++;
            CHECK((detail & 0x1e00) == 0x1e00, 50);
            if (results == 1) {
                text(0x800, L"キョウはてんき");
                text(0x200, L"きょうはてんき");
                boundaries(0x1000, 3, 4, 7);
                boundaries(0x400, 3, 4, 7);
            } else
                text(0x800, L"ア");
        } else if (!detail)
            cancelled++;
        else
            CHECK((detail & 0x1bf) == 0x1bf, 51);
        return 0;
    }
    if (msg == 0x100) {
        if (key == 0x71) {
            CHECK(phase++ == 0, 52);
            inspect();
        }
        if (key == 0x72) {
            CHECK(phase++ == 1 && changed == 3, 53);
            U out[32];
            CHECK(ImmGetCandidateListW(im, 0, out, sizeof out) && out[2] == 3 && !out[3], 54);
            CHECK(((W *)(out + 9))[0] == L'天' && ImmGetCompositionStringW(im, 128, 0, 0) == 6, 55);
            CHECK(ImmNotifyIME(im, 0x12, 0, 2), 56);
            CHECK(ImmGetCompositionStringW(im, 256, 0, 0) == 4, 57);
        }
        if (key == 0x73) {
            CHECK(phase++ == 2 && results == 1 && closed == 1 && ends == 1, 58);
            U n = 9;
            CHECK(!ImmGetCandidateListCountA(im, &n) && !n, 59);
            CHECK(ImmSetConversionStatus(im, 27, 0), 60);
            mode(27);
        }
        if (key == 0x74) {
            CHECK(phase++ == 3 && results == 2 && ends == 2 && mode_events == 1, 61);
            CHECK(ImmSetConversionStatus(im, 25, 0), 62);
        }
        if (key == 0x78) {
            CHECK(phase == 4 && starts == 3 && ends == 3 && cancelled == 1 && mode_events == 2, 63);
            CHECK(ImmGetCompositionStringW(im, 8, 0, 0) == -1 &&
                      ImmGetCompositionStringA(im, 0x800, 0, 0) == -1,
                  64);
            CHECK(ImmReleaseContext(w, im), 65);
            CHECK(ImmGetCompositionStringA(im, 8, 0, 0) == -2, 66);
            ExitProcess(0);
        }
        return 0;
    }
    return DefWindowProcW(w, msg, key, detail);
}
void start(void) {
    Class wc = {0};
    wc.instance = GetModuleHandleW(0);
    wc.name = L"読みと変換候補";
    wc.proc = procedure;
    CHECK(RegisterClassW(&wc), 1);
    H w = CreateWindowExW(0, wc.name, wc.name, 0x80000000, 0, 0, 160, 96, 0, 0, wc.instance, 0);
    CHECK(w, 2);
    im = ImmGetContext(w);
    CHECK(im && ImmSetOpenStatus(im, 1), 3);
    mode(25);
    CHECK(!ImmSetConversionStatus(im, ~0u, 0), 4);
    mode(25);
    ShowWindow(w, 5);
    Message msg;
    for (;;) {
        CHECK(GetMessageW(&msg, 0, 0, 0) > 0, 5);
        if (msg.msg == 0x100 && msg.wp == 0xe5)
            CHECK(ImmGetVirtualKey(w) != 0xe5, 6);
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

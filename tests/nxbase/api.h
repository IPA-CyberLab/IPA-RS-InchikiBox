// Trace changes, not just isolated points. Each row or column is sampled
// one screen pixel at a time. Store the signed start of each run and the
// returned hit code; fixed-size output catches unexpectedly many regions.
#include "../ncbase/api.h"
static void scan(H h, Rect r, int column, int offset) {
    int width = r.right - r.x, height = r.bottom - r.y;
    int limit = column ? height : width;
    if (offset < 0)
        offset += column ? width : height;
    note(0x80000000u | ((U)column << 29) | (W)offset);
    U previous = ~0u;
    for (int i = -1; i <= limit; i++) {
        int x = r.x + (column ? offset : i), y = r.y + (column ? i : offset);
        U where = (W)x | ((U)y << 16);
        U code = (W)SendMessageW(h, NcHit, 0, where);
        if (code != previous)
            note(code << 16 | (W)i);
        previous = code;
    }
}
static inline void inspect_frame(U style, U ex, int maximized, U group) {
    H h = framed(style, ex, basic);
    ShowWindow(h, maximized ? 3 : 8);
    Rect r;
    CHECK(GetWindowRect(h, &r), 62);
    add_rect(&r);
    const int row[2][6] = {{0, 3, 7, 8, 9, 18}, {11, 19, 24, 28, 30, 31}};
    const int col[2][8] = {{0, 3, 4, 7, 8, 15, 27, 110}, {-3, -7, -8, -16, -42, -76, -92, -122}};
    if (group < 2) {
        for (U i = 0; i < 6; i++)
            scan(h, r, 0, row[group][i]);
    } else if (group < 4) {
        for (U i = 0; i < 8; i++)
            scan(h, r, 1, col[group - 2][i]);
    } else {
        const int bottom[] = {47, 117, -1, -3, -4, -7, -8, -9};
        for (U i = 0; i < COUNT(bottom); i++)
            scan(h, r, 0, bottom[i]);
    }
    finish_frame(h);
}
static U custom, phase;
static Word limited(H h, U m, Word w, Word l) {
    if (m == 36) {
        int *p = (int *)l;
        if (custom & 1) {
            p[6] = 218;
            p[7] = 119;
        }
        if (custom & 2) {
            p[8] = 366;
            p[9] = 194;
        }
        if (custom & 4) {
            p[2] = 422;
            p[3] = 271;
            p[4] = 15;
            p[5] = 14;
        }
        phase++;
    }
    if (m == 70 && (custom & 8))
        return 0;
    return DefWindowProcW(h, m, w, l);
}
static void record_limits(H h) {
    Rect a, b;
    CHECK(GetWindowRect(h, &a) && GetClientRect(h, &b), 63);
    note(phase);
    add_rect(&a);
    add_rect(&b);
    phase = 0;
}
static inline void size_sequence(U style, U ex, U flags) {
    custom = flags;
    setup(parent_name, limited, 0, 0);
    H h = CreateWindowExW(ex, parent_name, L"寸法の試験", style, 19, 15, 53, 32, 0, 0, owner(), 0);
    CHECK(h, 64);
    record_limits(h);
    OBS(ShowWindow(h, 8));
    record_limits(h);
    OBS(MoveWindow(h, 67, 33, 61, 33, 1));
    record_limits(h);
    OBS(MoveWindow(h, 67, 33, 487, 289, 1));
    record_limits(h);
    OBS(ShowWindow(h, 3));
    record_limits(h);
    OBS(ShowWindow(h, 9));
    record_limits(h);
    OBS(MoveWindow(h, 81, 12, 136, 39, 0));
    record_limits(h);
    finish_frame(h);
}

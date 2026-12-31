// Make a terminal's last key arrive *after* the relay polls writable,
// but *before* it tries to send the next frame. No timing assumptions.
#include "../src/seat_io.h"
#include "../src/input.h"
#include "../src/seatinput.h"
enum { Pair = Audit == 0xc000003e ? 53 : 199 };
#define CHECK(c)                                                                                   \
    do {                                                                                           \
        if (!(c))                                                                                  \
            quit(1 + __LINE__ % 253);                                                              \
    } while (0)
static const u8 frame[LargeFrame];
static void stale_poll(void) {
    int fds[2];
    CHECK(!sys(Pair, 1, 1 | Nonblock, 0, (long)fds, 0));
    PollFd p = {fds[0], Input | Output, 0};
    wait_io(&p, 1);
    CHECK(p.ready == Output);
    // These are two complete key records followed by an incomplete
    // coordinate. Never forward the incomplete record to a fresh seat.
    u8 final[] = {0, 'A', 1, 27, 128, LeftDown, 45};
    CHECK(emit(fds[1], final, sizeof final));
    CHECK(!call(Close, fds[1], 0, 0));
    ViewerInput state = {0};
    u8 out[4];
    unsigned n = 0, offset = 0, at = 0;
    for (unsigned i = 0; i < 8; i++) {
        if (i)
            wait_io(&p, 1);
        if (detach_viewer(fds[0], p.ready, frame, &offset, 1, &state, out, &n)) {
            CHECK(at == 4 && !n && !state.held);
            call(Close, fds[0], 0, 0);
            return;
        }
        if (n) {
            CHECK(n == 2 && at < 4 && out[0] == final[at] && out[1] == final[at + 1]);
            at += n;
            n = 0;
        }
    }
    quit(254);
}
void boot(void) {
    stale_poll();
    for (unsigned action = 0; action < 256; ++action) {
        u8 private_record[] = {SeatRecord, action, 0, 0};
        CHECK(!valid_layout_record(private_record, 0) && !valid_layout_record(private_record, 1));
    }
    quit(0);
}

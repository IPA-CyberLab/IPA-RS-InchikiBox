#include "../gdiscale/api.h"
void start(void) {
    setup(6, 2, 13, -1);
    // Equal-ratio ties, odd/even centers and a subrectangle.
    for (int m = 1; m <= 3; m++) {
        note(SetStretchBltMode(D, m));
        for (int n = 6; n <= 13; n++) {
            int w = n % 4 + 1;
            note(SCALE(0, 0, w, 1, 0, 0, n, 1));
            flush();
            for (int x = 0; x < w; x++)
                note(get(&dst, x, 0));
        }
    }
    finish();
}

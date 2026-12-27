// Extend the same open handle from a small stream to the first or
// second cluster. Each row starts with a newly created file. Compare the
// allocation independently of the logical end and the next write size.
#include "../rvbase/api.h"
#ifndef CLUSTER_FIRST
// The original six-row control intentionally exceeds the ordinary
// noninteractive request quota. The measured pairs have three rows.
#define CLUSTER_FIRST 0
#define CLUSTER_END 6
#endif
static void boundaries(const W *leaf, U initial) {
    static const U second[] = {4095, 4096, 4097, 4697, 8191, 8192};
    CHECK(CreateDirectoryW(ROOT, 0), 81);
    for (U i = CLUSTER_FIRST; i < CLUSTER_END; i++) {
        H h = writable(leaf, 1);
        U ends[] = {initial, second[i], 8193, 12289, 16385, 20481};
        U offset = 0;
        for (U j = 0; j < 6; j++) {
            if (ends[j] > offset)
                write_length(h, ends[j] - offset);
            offset = ends[j];
            sample_stream(h);
        }
        drop(h);
        h = writable(leaf, 3);
        sample_stream(h);
        drop(h);
        erase(leaf);
    }
    close_watch();
}

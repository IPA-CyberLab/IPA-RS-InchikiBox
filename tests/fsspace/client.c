#include "volume.h"
static void space(const W *path) {
    U s = 0, b = 0, f = 0, t = 0;
    prepare();
    note(GetDiskFreeSpaceW(path, &s, &b, &f, &t));
    note(GetLastError());
    note(s == spc);
    note(b == bps);
    note(f <= t);
    note(t == clusters);
    Q avail = 0, total = 0, free = 0;
    prepare();
    note(GetDiskFreeSpaceExW(path, &avail, &total, &free));
    note(GetLastError());
    note(total > 0 && total == (Q)clusters * spc * bps);
    note(avail <= free && free <= total);
}
void start(void) {
    identify();
    note(spc != 0 && !(spc & (spc - 1)));
    note(bps >= 512 && !(bps & (bps - 1)));
    note(clusters > 0 && free_clusters <= clusters);
    space(root);
    space(0);
    space(current);
    space(L".");
    space(path);
    space(L"missing-path");
    prepare();
    note(GetDiskFreeSpaceExW(root, 0, 0, 0));
    note(GetLastError());
    finish();
}

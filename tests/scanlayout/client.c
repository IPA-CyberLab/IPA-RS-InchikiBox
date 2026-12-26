#include "../ntscan/directory.h"
// All scans select the same file through a counted name. Don't record
// volatile timestamps, file IDs or volume-specific physical allocations.
static void layout(U kind, U offset, U id) {
    String pattern = {18, 18, L"alpha.txt"};
    prepare();
    U status = NtQueryDirectoryFile(directory, 0, 0, 0, &io, &data, 512, kind, 1, &pattern, 1);
    note(status);
    note(io.status);
    note((U)io.information);
    note(data.x[0]);
    note(data.x[kind == 12 ? 2 : 15]);
    note(data.w[offset / 2]);
    note(data.w[offset / 2 + 8]);
    note(kind == 12 || (data.q[1] && data.q[2] && data.q[3] && data.q[4]));
    note(kind == 12 || data.q[5] == 4);
    note(kind == 12 || (data.x[14] & 32));
    note(!id || data.q[id / 8] == first_id);
}
void start(void) {
    setup();
    layout(1, 64, 0);
    layout(2, 68, 0);
    layout(3, 94, 0);
    layout(12, 12, 0);
    layout(37, 104, 96);
    layout(38, 80, 72);
    layout(60, 88, 72);
    end_scan();
}

#include "../fsspace/volume.h"
static U query(U kind) {
    prepare();
    U result = NtQueryVolumeInformationFile(file, &io, &data, sizeof data, kind);
    note(result);
    note(GetLastError());
    note(io.status);
    return result;
}
void start(void) {
    identify();
    query(1);
    note(data.q[0] != 0);
    note(data.x[2] == serial);
    note(data.x[3] == 2 * length(label));
    note(equal(data.w + 9, label, length(label)));
    note(io.information >= 18 + data.x[3]);
    note(io.information == 18 + data.x[3]);
    query(3);
    note((U)io.information);
    note(data.q[0] > 0 && data.q[1] <= data.q[0]);
    note(data.q[0] == clusters);
    note(data.x[4] == spc);
    note(data.x[5] == bps);
    query(4);
    note((U)io.information);
    note(data.x[0]);
    query(5);
    note((U)io.information == 12 + data.x[2]);
    note(data.x[0] == flags);
    note(data.x[1] == component);
    note(data.x[2] == 2 * length(fs));
    note(equal(data.w + 6, fs, length(fs)));
    query(7);
    note((U)io.information);
    note(data.q[0] == clusters);
    note(data.q[1] <= data.q[2] && data.q[2] <= data.q[0]);
    note(data.x[6] == spc);
    note(data.x[7] == bps);
    query(11);
    note((U)io.information);
    note(data.x[0] == bps);
    note(data.x[1] >= bps);
    note(data.x[2] >= bps);
    note(data.x[3] >= bps);
    prepare();
    note(GetFileInformationByHandle(file, &data));
    note(data.x[7] == serial);
    prepare();
    note(GetFileInformationByHandleEx(file, 18, &data, 24));
    note(data.x[0] == serial);
    finish();
}

#include "../localeid/api.h"
static void inspect(U cp, U w, U flags) {
    reset();
    record(w ? GetCPInfoExW(cp, flags, &data) : GetCPInfoExA(cp, flags, &data), 0);
    U n = w ? 136 : 71;
    note(data.x[0]);
    note(data.x[4]);
    note(data.x[5]);
    note(data.x[35]);
    note(data.x[n - 1]);
    note(data.x[n]);
}
void start(void) {
    inspect(932, 0, 1);
    inspect(0xfffe, 0, 0);
    inspect(0xfffe, 1, 0);
    inspect(65001, 1, 1);
    inspect(65001, 1, 0xffffffff);
    inspect(65001, 0, 0xffffffff);
    inspect(65001, 0, 0);
    inspect(65001, 1, 0);
    inspect(932, 0, 0);
    inspect(932, 1, 0);
    inspect(932, 1, 1);
    done();
}

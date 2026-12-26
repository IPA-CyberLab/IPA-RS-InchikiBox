// Persist a launch counter and verify the Japanese REG_SZ installed with it.
#include "common.h"
void start(void) {
    H key;
    CHECK(!RegOpenKeyExW(ROOT, KEY, 0, 3, &key), 1);
    CHECK(check_title(key), 2);
    U count = 0, size = 4, type;
    CHECK(!RegQueryValueExW(key, L"起動回数", 0, &type, &count, &size) && type == 4 && size == 4,
          3);
    CHECK(count < 100, 4);
    count++;
    CHECK(!RegSetValueExW(key, L"起動回数", 0, 4, &count, 4), 5);
    CHECK(!RegFlushKey(key) && !RegCloseKey(key), 6);
    ExitProcess(40 + count);
}

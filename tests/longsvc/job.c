// Same ServiceMain as the small service, with a separate PE entry which
// reads bytes across several archive pages before connecting to SCM.
#include "../services/job.c"
enum { DataSize = 2 * 1024 * 1024 + 128 * 1024 };
extern const volatile unsigned char payload[DataSize];
void staged_start(void) {
    CHECK(payload[0] == 37 && payload[65535] == 61 && payload[65536] == 17 &&
              payload[2 * 1024 * 1024] == 31 && payload[DataSize - 1] == 173,
          60);
    mark('V');
    start();
}

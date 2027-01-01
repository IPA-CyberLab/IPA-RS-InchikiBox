#include "../copyflow/api.h"
// Keep the random input within the IPC cap, but cross many internal 4 KiB transfers.
enum { Payload = 8193, Prefix = 65536, Size = 2 * Prefix + 1 };
API int SetFilePointerEx(Q, Q, Q *, D);
API Q GetStdHandle(D);

// Keep every read including the largest requested buffer below the
// session's aggregate IPC budget. The other configuration tests the cap.
#define COPY_BYTES 8193
#include "../copyflow/client.c"

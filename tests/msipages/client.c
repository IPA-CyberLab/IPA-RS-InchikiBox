// The full sequence exhausts the non-interactive Linux worker's I/O allowance.
#define LAST_SIZE 12288
#define LENGTHS 4095, 4096, 4097, 4151, 4152, 8191, 8192, 8193, 12288, 12288
#include "transfer.h"

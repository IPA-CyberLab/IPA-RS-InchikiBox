#pragma once
// The host chooses a bounded quota before cloning. A state file and a
// guest command line can neither select nor enlarge it. The per-transfer
// and total IPC allowances remain independent of the storage capacity.
enum { BaseVolume = 64 * 1024, LargestVolume = 1024 * 1024 };
static unsigned volume_size_option(const char *text) {
    unsigned size = 0;
    if (!*text || *text == '0')
        return 0;
    for (; *text; text++) {
        if (*text < '0' || *text > '9' || size > LargestVolume / 1024 / 10)
            return 0;
        size = size * 10 + (*text - '0');
    }
    if (size < BaseVolume / 1024 || size > LargestVolume / 1024 || (size & (size - 1)))
        return 0;
    return size * 1024;
}

#include "peicons.h"
static int msi_icon_read(void *arg, unsigned offset, void *dest, unsigned n) {
    unsigned slot = *(const unsigned *)arg;
    return !msi_stream_piece(msi_external, slot, offset, dest, n);
}
static u32 msi_image_icon(unsigned slot, unsigned size) {
    if (size < 512 || size > CfLinks * 512)
        return 50;
    LinkInput in = {.source = &slot, .read = msi_icon_read};
    return icon_resource_file(&in, size) ? 0 : MsiInvalid;
}

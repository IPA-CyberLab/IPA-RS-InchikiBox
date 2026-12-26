// Translation for the status values emitted by the implemented I/O paths.
// An unknown status is not evidence that Windows has no conversion for it.
static u32 dos_status(u32 status) {
    switch (status) {
    case 0:
        return 0;
    case 0x00000103:
        return 997;
    case 0xc0000008:
        return 6;
    case 0xc000000d:
        return 87;
    case 0xc0000010:
        return 1;
    case 0xc0000011:
        return 38;
    case 0xc0000022:
        return 5;
    case 0xc0000023:
        return 122;
    case 0xc0000034:
        return 2;
    case 0xc0000035:
        return 183;
    case 0xc000003a:
        return 3;
    case 0xc0000043:
        return 32;
    case 0xc000009a:
        return 1450;
    case 0xc00000bb:
        return 50;
    default:
        fail("unmapped NTSTATUS", status);
    }
}

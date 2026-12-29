// Translation for the status values emitted by the implemented native paths.
// An unknown status is not evidence that Windows has no conversion for it.
static u32 dos_status(u32 status) {
    switch (status) {
    case 0:
        return 0;
    case 0x00000102:
        return 1460;
    case 0x00000103:
        return 997;
    case 0x80000005:
        return 234;
    case 0xc000020d:
    case 0xc000013b:
        return 64;
    case 0xc000014b:
        return 109;
    case 0xc00000b0:
        return 233;
    case 0xc00000b1:
        return 232;
    case 0xc00000b2:
        return 535;
    case 0xc00000b3:
        return 536;
    case 0xc0000120:
        return 995;
    case 0xc0000004:
        return 24;
    case 0xc0000005:
        return 998;
    case 0xc0000008:
        return 6;
    case 0xc0000017:
        return 8;
    case 0xc0000019:
    case 0xc0000018:
    case 0xc000009f:
    case 0xc000002d:
        return 487;
    case 0xc000004e:
    case 0xc000001a:
    case 0xc0000045:
    case 0xc00000f2:
    case 0xc000000d:
        return 87;
    case 0xc0000010:
        return 1;
    case 0xc0000011:
        return 38;
    case 0xc000001f:
    case 0xc0000022:
    case 0xc0000056:
        return 5;
    case 0xc0000023:
        return 122;
    case 0xc0000033:
        return 123;
    case 0xc0000034:
        return 2;
    case 0xc0000035:
        return 183;
    case 0xc000003a:
        return 3;
    case 0xc0000043:
        return 32;
    case 0xc0000047:
        return 298;
    case 0xc000007f:
        return 112;
    case 0xc000009a:
        return 1450;
    case 0xc00000bb:
        return 50;
    case 0xc0000106:
        return 206;
    case 0xc000011f:
        return 4;
    case 0xc0000243:
        return 1224;
    default:
        fail("unmapped NTSTATUS", status);
    }
}

// BITMAPFILEHEADER followed by a BITMAPINFOHEADER and bottom-up
// BI_RGB rows. Each 48-byte row is naturally DWORD aligned.
_Static_assert(Bytes == 630 && (Columns * 3) % 4 == 0, "bitmap file");
static const Byte file_header[54] = {'B',
                                     'M',
                                     Bytes & 255,
                                     Bytes >> 8,
                                     [10] = 54,
                                     [14] = 40,
                                     [18] = Columns,
                                     [22] = Rows,
                                     [26] = 1,
                                     [28] = 24,
                                     [34] = (3 * Pixels) & 255,
                                     [35] = (3 * Pixels) >> 8};
typedef struct {
    Word channel;
    U length;
    const Byte *data;
} SharedFile;
_Static_assert(sizeof(SharedFile) == 24, "COPYDATASTRUCT");
typedef struct {
    Byte bytes[Bytes];
} File;
static void encode_file(File *f) {
    CHECK(GdiFlush(), 20);
    for (U i = 0; i < 54; i++)
        f->bytes[i] = file_header[i];
    for (U y = 0; y < Rows; y++)
        for (U x = 0; x < Columns; x++) {
            U p = page.color[(Rows - 1 - y) * Columns + x], at = 54 + 3 * (y * Columns + x);
            f->bytes[at] = p;
            f->bytes[at + 1] = p >> 8;
            f->bytes[at + 2] = p >> 16;
        }
}
static int decode_file(Sheet *p, const Byte *b, U length) {
    if (!b || length != Bytes)
        return 0;
    for (U i = 0; i < 54; i++)
        if (b[i] != file_header[i])
            return 0;
    CHECK(GdiFlush(), 21);
    for (U y = 0; y < Rows; y++)
        for (U x = 0; x < Columns; x++) {
            U at = 54 + 3 * (y * Columns + x);
            p->color[(Rows - 1 - y) * Columns + x] =
                b[at] | ((U)b[at + 1] << 8) | ((U)b[at + 2] << 16);
        }
    return 1;
}
static int store(void) {
    File f;
    encode_file(&f);
    H file = CreateFileW(ImagePath, 0x40000000, 0, 0, 2, 0x80, 0);
    if (file == (H)-1)
        return 0;
    U used = 0, n;
    while (used < Bytes) {
        if (!WriteFile(file, f.bytes + used, Bytes - used, &n, 0) || !n || n > Bytes - used)
            break;
        used += n;
    }
    return CloseHandle(file) && used == Bytes;
}
static int restore(void) {
    H file = CreateFileW(ImagePath, 0x80000000, 1, 0, 3, 0x80, 0);
    if (file == (H)-1)
        return GetLastError() == 2 ? 0 : -1;
    Byte bytes[Bytes + 1];
    U used = 0, n;
    int ok = 1;
    while (used < sizeof bytes) {
        if (!ReadFile(file, bytes + used, sizeof bytes - used, &n, 0) || n > sizeof bytes - used) {
            ok = 0;
            break;
        }
        if (!n)
            break;
        used += n;
    }
    return CloseHandle(file) && ok && decode_file(&page, bytes, used) ? 1 : -1;
}
static int send_file(void) {
    H peer = FindWindowW(RECEIVER, 0);
    if (!peer)
        return 0;
    File f;
    encode_file(&f);
    SharedFile packet = {Kind, Bytes, f.bytes};
    return SendMessageW(peer, 0x4a, (Word)window, (Word)&packet) == Bytes;
}
static Word receive_file(H sender, const SharedFile *packet) {
    if (!sender || sender != FindWindowW(RECEIVER, 0) || !packet || packet->channel != Kind ||
        !decode_file(&mail, packet->data, packet->length))
        return 0;
    available = 1;
    status = L"受信しました";
    CHECK(InvalidateRect(window, 0, 0), 22);
    return Bytes;
}

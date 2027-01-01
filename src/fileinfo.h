// Map the small Win32 information class enum to FILE_INFORMATION_CLASS.
// Zero here is reserved for the original BY_HANDLE_FILE_INFORMATION.
static unsigned file_query_size(unsigned kind) {
    switch (kind) {
    case 0:
        return 52;
    case 4:
        return 40;
    case 5:
    case 59:
        return 24;
    case 6:
    case 9:
    case 35:
        return 8;
    case 7:
    case 8:
    case 16:
        return 4;
    case 34:
        return 56;
    default:
        return 0;
    }
}
// Shared NT / Win32 encoder. The broker returns one coherent snapshot even
// when the second guest is changing this file concurrently.
static u32 encode_disk_info(const Message *m, unsigned kind, u64 output, u32 capacity,
                            unsigned *written) {
    unsigned size = file_query_size(kind);
    if (m->n < DetailsName + 2 || (m->n & 1) || m->n > DetailsName + NameUnits * 2)
        fail("file information length", m->n);
    u64 length = decode(m->data + 56, 8), allocation = decode(m->data + 64, 8);
    u32 links = !m->data[36];
    u8 data[4 + 2 * PathUnits] = {0};
    switch (kind) {
    case 0: // Times use DWORD alignment in BY_HANDLE_FILE_INFORMATION.
        memcpy(data, m->data + 32, 4);
        memcpy(data + 4, m->data, 24);
        memcpy(data + 28, m->data + 48, 4);
        encode(data + 32, 4, length >> 32);
        encode(data + 36, 4, length);
        encode(data + 40, 4, links);
        memcpy(data + 44, m->data + 44, 4);
        memcpy(data + 48, m->data + 40, 4);
        break;
    case 4: // Basic
        memcpy(data, m->data, 36);
        break;
    case 5: // Standard
        encode(data, 8, allocation);
        encode(data + 8, 8, length);
        encode(data + 16, 4, links);
        data[20] = m->data[36];
        data[21] = m->data[37];
        break;
    case 6: // Internal
        memcpy(data, m->data + 40, 8);
        break;
    case 7: // No extended attributes on session files.
        break;
    case 8: // Access
        encode(data, 4, m->b);
        break;
    case 9: // Counted, volume-relative UTF-16 without a terminator.
        size = 4 + relative_name(m, data + 4);
        encode(data, 4, size - 4);
        break;
    case 16: // Mode (including FILE_SYNCHRONOUS_IO_NONALERT)
        encode(data, 4, m->c);
        break;
    case 34: // NetworkOpen
        memcpy(data, m->data, 32);
        encode(data + 32, 8, allocation);
        encode(data + 40, 8, length);
        memcpy(data + 48, m->data + 32, 4);
        break;
    case 35: // AttributeTag. This volume has no reparse points.
        memcpy(data, m->data + 32, 4);
        break;
    case 59: // FileId: volume serial and zero-extended 128-bit identifier.
        memcpy(data, m->data + 48, 8);
        memcpy(data + 8, m->data + 40, 8);
        break;
    }
    *written = capacity < size ? capacity : size;
    memcpy(access_at(output, *written, W), data, *written);
    return capacity < size ? 234 : 0;
}
static u32 query_disk_info(u64 handle, unsigned kind, u64 output, u32 capacity, unsigned *written) {
    unsigned size = file_query_size(kind);
    if (!size)
        return 50;
    if (capacity < size)
        return 24;
    if (!output)
        return 87;
    Message m = {
        .op = FileDetails, .value = handle, .a = !kind || kind == 4 || kind == 34 || kind == 35};
    if (!rpc(&m))
        return m.error;
    return encode_disk_info(&m, kind, output, capacity, written);
}
static u32 set_disk_info(u64 handle, unsigned kind, u64 input, u32 size) {
    Message m = {.value = handle};
    if (kind == 4) {
        if (size < 40)
            return 24;
        m.op = ChangeDetails;
        m.n = 40;
        memcpy(m.data, access_at(input, 40, R), 40);
    } else if (kind == 13 || kind == 64) {
        if (size < (kind == 13 ? 1u : 4u))
            return 24;
        m.op = MarkDeletion;
        m.b = kind == 64;
        m.a = m.b ? load(input, 4) : !!load(input, 1);
    } else if (kind == 19 || kind == 20) {
        if (size < 8)
            return 24;
        u64 length = load(input, 8);
        if (length >> 63)
            return 87;
        m.op = kind == 19 ? AllocateDisk : ResizeDisk;
        m.a = length;
        m.b = length >> 32;
    } else
        return 50;
    return rpc(&m) ? 0 : m.error;
}
static u32 handle_info(unsigned id, const u64 *a) {
    unsigned written = 0, status;
    if (id == ApiGetFileInformationByHandle)
        status = query_disk_info(a[0], 0, a[1], 52, &written);
    else if (id == ApiGetFileInformationByHandleEx) {
        unsigned kind;
        switch ((u32)a[1]) {
        case 0:
            kind = 4;
            break;
        case 1:
            kind = 5;
            break;
        case 2:
            kind = 9;
            break;
        case 9:
            kind = 35;
            break;
        case 10:
        case 11:
        case 14:
        case 15:
        case 19:
        case 20:
            return win_directory(a);
        case 18:
            kind = 59;
            break;
        default:
            return error(50);
        }
        status = query_disk_info(a[0], kind, a[2], a[3], &written);
    } else if (id == ApiSetFileInformationByHandle) {
        unsigned mode = a[1], kind = mode == 0    ? 4
                                     : mode == 4  ? 13
                                     : mode == 5  ? 19
                                     : mode == 6  ? 20
                                     : mode == 21 ? 64
                                                  : 0;
        if (!a[2])
            return error(87);
        status = (mode == 3 || mode == 22) ? rename_file(a[0], a[2], a[3], mode)
                                           : set_disk_info(a[0], kind, a[2], a[3]);
        if (status == 267)
            status = 87;
        if (status == CannotDelete)
            status = 5;
    } else {
        Message m = {.op = SetDiskAttributes, .a = a[1]};
        if (!file_argument(&m, a[0], id == ApiSetFileAttributesW))
            return 0;
        return rpc(&m);
    }
    return status ? error(status) : 1;
}

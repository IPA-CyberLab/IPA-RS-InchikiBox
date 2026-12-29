// Framed, bounded write set for one fresh, assigned machine product.
// All coordinates are Windows names. An HKCR key maps into the machine
// Classes branch, never the host, and is stored in its original form in
// component metadata. No handles, pointer widths or native padding on wire.
enum { RegBatchLimit = 2048, RegBatchHeader = 10, RegKeyOnly = 16, RegPathAppend = 32 };
static const u8 reg_marker[8] = {'I', 'B', 'R', 'E', 'G', 0, 0, 1};
typedef struct {
    unsigned n;
    u8 bytes[RegBatchLimit];
} RegBatch;
typedef struct {
    Name key, value;
    unsigned root, type, size;
    u8 data[ValueBytes];
} RegEdit;
static int product_reg_path(Name *path, unsigned root, const Name *key) {
    unsigned hive = root & ~RegKeyOnly;
    if (hive > 2 || !key->ch[0] || units(key) >= NameUnits)
        return 0;
    if (hive == 0) {
        unsigned n = units(&class_root);
        if (n + 1 + units(key) >= NameUnits)
            return 0;
        *path = class_root;
        path->ch[n++] = '\\';
        memcpy(path->ch + n, key->ch, 2 * (units(key) + 1));
    } else
        *path = *key;
    return subkey(path, machine_keys + 1) && (hive == 1 || machine_software(path));
}
static int product_reg_valid(const RegEdit *edit) {
    if (edit->root == RegPathAppend)
        return !edit->value.ch[0] && !edit->size && !edit->type && valid_path_folder(&edit->key);
    Name path;
    if (!product_reg_path(&path, edit->root, &edit->key) ||
        !valid_type(edit->type, edit->size))
        return 0;
    if (edit->root & RegKeyOnly)
        return !edit->type && !edit->size && !edit->value.ch[0];
    if (edit->type == 3 || edit->type == 4)
        return 1;
    if ((edit->type != 1 && edit->type != 2) || edit->size < 2 ||
        decode(edit->data + edit->size - 2, 2))
        return 0;
    for (unsigned i = 0; i < edit->size - 2; i += 2) {
        unsigned c = decode(edit->data + i, 2);
        if (!c || (c >= 0xdc00 && c < 0xe000))
            return 0;
        if (c >= 0xd800 && c < 0xdc00) {
            i += 2;
            unsigned next = decode(edit->data + i, 2);
            if (next < 0xdc00 || next >= 0xe000)
                return 0;
        }
    }
    return 1;
}
static int product_reg_read(RegEdit *edit, const u8 *src, unsigned n, unsigned *pos) {
    if (*pos > n || n - *pos < 6 || n > RegBatchLimit)
        return 0;
    const u8 *p = src + *pos;
    unsigned a = 2 * p[2], b = 2 * p[3], c = decode(p + 4, 2);
    *edit = (RegEdit){.root = p[0], .type = p[1], .size = c};
    if (6 + a + b + c > n - *pos || c > ValueBytes ||
        !registry_name(&edit->key, p + 6, a, 1) ||
        !registry_name(&edit->value, p + 6 + a, b, 0))
        return 0;
    memcpy(edit->data, p + 6 + a + b, c);
    *pos += 6 + a + b + c;
    return product_reg_valid(edit);
}
static int product_reg_add(RegBatch *batch, const RegEdit *edit) {
    unsigned a = units(&edit->key), b = units(&edit->value);
    if (batch->n > RegBatchLimit || !product_reg_valid(edit) || b >= NameUnits ||
        6 + 2 * (a + b) + edit->size > RegBatchLimit - batch->n)
        return 0;
    u8 *p = batch->bytes + batch->n;
    p[0] = edit->root;
    p[1] = edit->type;
    p[2] = a;
    p[3] = b;
    encode(p + 4, 2, edit->size);
    for (unsigned i = 0; i < a; i++)
        encode(p + 6 + 2 * i, 2, edit->key.ch[i]);
    for (unsigned i = 0; i < b; i++)
        encode(p + 6 + 2 * (a + i), 2, edit->value.ch[i]);
    memcpy(p + 6 + 2 * (a + b), edit->data, edit->size);
    batch->n += 6 + 2 * (a + b) + edit->size;
    return 1;
}
static unsigned product_reg_size(const RegBatch *batch) {
    return batch->n ? RegBatchHeader + batch->n : 0;
}
static void product_reg_encode(u8 *dst, const RegBatch *batch) {
    if (batch->n) {
        memcpy(dst, reg_marker, 8);
        encode(dst + 8, 2, batch->n);
        memcpy(dst + RegBatchHeader, batch->bytes, batch->n);
    }
}

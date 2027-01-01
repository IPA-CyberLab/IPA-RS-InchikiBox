#pragma once
// One locally registered machine product per fresh scoped package volume.
// Its installer database is a separate, immutable VFS file. Only these
// public fields, never an MSI database, cross this broker interface.
enum {
    ProductId,
    ProductUpgrade,
    ProductPackage,
    ProductVersion,
    ProductLanguage,
    ProductTitle,
    ProductPublisher,
    ProductFields,
    ProductBytes = ProductFields * 2 * NameUnits,
    ProductCacheLimit = 256 * 1024 * 1024
};
enum { LinkLimit = 2048, LinkFeatures = 16 };
typedef struct {
    unsigned n;
    u8 bytes[LinkLimit];
} ProductLinks;
typedef struct {
    Name fields[ProductFields];
    ProductLinks links;
    // The immutable cache supplies the installation time and byte count.
    Name icon;
    unsigned panel, kilobytes;
    u64 installed;
    u32 uses[LinkFeatures];
    u16 used_on[LinkFeatures];
} ProductRecord;
static ProductRecord saved_product;
enum {
    ArpVisible = 1, ArpNoModify = 2, ArpNoRepair = 4, ArpNoRemove = 8,
    ArpRecordBytes = 4 + 2 * NameUnits
};
static int product_number(const Name *value, int version, u32 *out) {
    unsigned k = 0, n = 0, part = 0, result = 0;
    for (unsigned i = 0; i < NameUnits; i++) {
        unsigned c = value->ch[i];
        if (!c || c == '.') {
            if (!n || (version && k < 2 && part > 255) || (!version && c) || k >= 4)
                return 0;
            if (k < 3)
                result |= part << (!version || k == 2 ? 0 : k ? 16 : 24);
            k++;
            if (!c) {
                if (version && k < 3)
                    return 0;
                *out = result;
                return 1;
            }
            n = part = 0;
        } else {
            if (c < '0' || c > '9')
                return 0;
            n++;
            part = part * 10 + c - '0';
            if (part > 65535)
                return 0;
        }
    }
    return 0;
}

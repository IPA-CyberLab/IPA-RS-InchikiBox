// Generate both directions from the same reviewed rows. The compiler
// diagnoses duplicate keys or names. 0 is not a supported ordinal.
static int sparse_exports(unsigned owner) {
    return owner == Msi || owner == OleAut || owner == Shlwapi || owner == ActiveDs;
}
static unsigned service_number(unsigned id) {
    switch (id) {
    case ApiADsGetObject:
        return 3;
#define MSI_EXPORT(number, name)                                                                   \
    case Api##name:                                                                                \
        return number;
#include "msiexports.def"
#define OLE_EXPORT MSI_EXPORT
#include "oleexports.def"
#undef OLE_EXPORT
#define SHL_EXPORT MSI_EXPORT
#include "shlexports.def"
#undef SHL_EXPORT
#undef MSI_EXPORT
    default:
        return 0;
    }
}
static unsigned numbered_service(unsigned owner, unsigned number) {
    if (owner == ActiveDs)
        return number == 3 ? ApiADsGetObject : ApiCount;
    if (owner == Shlwapi) {
        switch (number) {
#define SHL_EXPORT(number, name)                                                                   \
    case number:                                                                                   \
        return Api##name;
#include "shlexports.def"
#undef SHL_EXPORT
        default:
            return ApiCount;
        }
    }
    if (owner == OleAut) {
        switch (number) {
#define OLE_EXPORT(number, name)                                                                   \
    case number:                                                                                   \
        return Api##name;
#include "oleexports.def"
#undef OLE_EXPORT
        default:
            return ApiCount;
        }
    }
    if (owner != Msi)
        return ApiCount;
    switch (number) {
#define MSI_EXPORT(number, name)                                                                   \
    case number:                                                                                   \
        return Api##name;
#include "msiexports.def"
#undef MSI_EXPORT
    default:
        return ApiCount;
    }
}
static unsigned parse_export_number(const char *name) {
    if (*name != '#')
        return 0;
    unsigned value = 0;
    while (*++name) {
        if (*name < '0' || *name > '9')
            return 0;
        value = 10 * value + *name - '0';
        if (value > 65535)
            return 0;
    }
    return value;
}

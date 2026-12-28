// Generate both directions from the same reviewed rows. The compiler
// diagnoses duplicate keys or names. 0 is not a supported ordinal.
static unsigned msi_api_number(unsigned id) {
    switch (id) {
#define MSI_EXPORT(number, name)                                                                   \
    case Api##name:                                                                                \
        return number;
#include "msiexports.def"
#undef MSI_EXPORT
    default:
        return 0;
    }
}
static unsigned numbered_service(unsigned owner, unsigned number) {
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

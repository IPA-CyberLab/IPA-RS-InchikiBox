// Only query our unpublished test identifier, never enumerate reference products.
#include "../msiuse/api.h"
#include "../msipkg/report.h"
void start(void) {
    static const W id[] = L"{63D8F4A1-EB42-4CC6-8715-B02E18471ACC}";
    char product[39];
    narrow(product, id);
    for (D pass = 0; pass < 2; pass++) {
        D count = 0xabcde;
        W date = 0x7654;
        if (pass)
            append(",");
        number(pass ? MsiGetFeatureUsageA(product, "Trial", &count, &date)
                    : MsiGetFeatureUsageW(id, L"Trial", &count, &date));
        append(",");
        number(count == 0xabcde);
        append(",");
        number(date == 0x7654);
    }
    finish(0);
}

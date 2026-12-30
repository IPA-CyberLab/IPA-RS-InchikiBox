#include "msiproperties.h"
#include "msicondition.h"
#include "msiformat.h"
static u32 msi_package_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiMsiOpenPackageW:
    case ApiMsiOpenPackageA:
        return msi_open_package(a[0], 0, a[1], id == ApiMsiOpenPackageW);
    case ApiMsiOpenPackageExW:
    case ApiMsiOpenPackageExA:
        return msi_open_package(a[0], a[1], a[2], id == ApiMsiOpenPackageExW);
    }
    MsiSession *s = msi_session(a[0]);
    if (id == ApiMsiGetActiveDatabase) {
        if (!s)
            s = msi_product_session(a[0]);
        if (!s)
            return 0;
        MsiObject *db = msi_create(MsiDatabase, s->index);
        if (!db)
            return 0;
        msi_books[s->index].refs++;
        return db->token;
    }
    if (id == ApiMsiEvaluateConditionW || id == ApiMsiEvaluateConditionA) {
        unsigned n;
        if (!s || !a[1] || msi_read_text(a[1], id == ApiMsiEvaluateConditionW, &n))
            return ConditionError;
        return msi_evaluate(s, (MsiText){msi.scratch, n}, 1);
    }
    if (!s)
        return 6;
    return msi_property_api(s, id, a);
}

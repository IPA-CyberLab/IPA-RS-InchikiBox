#include "msimedia.h"
static u32 msi_open_info(int wide, const u64 *a) {
    if (!a[3] || (!(u32)a[0] && !a[1]))
        return 87;
    if (a[2])
        return 50;
    access_at(a[3], 4, W);
    if (!(u32)a[0] && msi_media_name(a[1], wide))
        return msi_media_info(a[3]);
    unsigned index;
    if ((u32)a[0]) {
        MsiObject *o = msi_lookup(a[0]);
        if (!o || o->kind != MsiDatabase)
            return 6;
        if (a[1])
            return 87;
        index = o->count;
        msi_books[index].refs++;
    } else {
        u32 status = msi_acquire_book(a[1], wide, &index);
        if (status)
            return status;
    }
    if (!msi_summary(msi_books + index)) {
        msi_drop(msi_books + index);
        return MsiInvalid;
    }
    return msi_publish_book(index, MsiSummary, a[3]);
}
static u32 msi_info_api(unsigned id, const u64 *a) {
    if (id == ApiMsiGetSummaryInformationW || id == ApiMsiGetSummaryInformationA)
        return msi_open_info(id == ApiMsiGetSummaryInformationW, a);
    MsiObject *o = msi_lookup(a[0]);
    if (!o || o->kind != MsiSummary)
        return 6;
    const MsiInfo *info = &msi_books[o->count].summary;
    if (id == ApiMsiSummaryInfoGetPropertyCount) {
        if (!a[1])
            return 87;
        save(a[1], 4, info->count);
        return 0;
    }
    unsigned prop = a[1];
    if (!msi_info_type(prop))
        return 1608;
    const MsiInfoField *field = info->field + prop;
    if (a[2])
        save(a[2], 4, field->type);
    if (field->type == 30)
        return msi_copy_text(field->text.s, field->text.n, id == ApiMsiSummaryInfoGetPropertyW,
                             a[5], a[6]);
    if ((field->type == 2 || field->type == 3) && a[3])
        save(a[3], 4, field->number);
    if (field->type == 64 && a[4])
        save(a[4], 8, field->number);
    return 0;
}

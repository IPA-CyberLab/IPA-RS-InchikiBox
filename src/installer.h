#include "msirecord.h"
#include "msidatabase.h"
#include "msifilehash.h"
#include "msiinfo.h"
#include "msipackage.h"
#include "msiaction.h"
#include "msiui.h"
#include "msiconfigure.h"
#include "msifeatureinfo.h"
#include "msilink.h"
#include "msiicons.h"
#include "msidisks.h"
#include "msiprovide.h"
static u32 msi_file_version(const u64 *a, int wide);
static u64 installer_api(unsigned id, const u64 *a) {
    if ((action_caller && action_caller != running + 1) ||
        (resident_first_helper && running >= resident_first_helper))
        fail("MSI access from a custom action helper thread", id);
    if (script_floor && !(id >= ApiMsiCreateRecord && id <= ApiMsiCloseAllHandles)) {
        switch (id) {
        case ApiMsiGetPropertyW:
        case ApiMsiGetPropertyA:
        case ApiMsiGetLanguage:
        case ApiMsiGetMode:
        case ApiMsiProcessMessage:
            break;
        case ApiMsiSetExternalUIRecord:
            return 120;
        case ApiMsiGetLastErrorRecord:
            return borrowed_package ? msi_last_record() : 0;
        case ApiMsiGetActiveDatabase:
            return 0;
        case ApiMsiEvaluateConditionA:
        case ApiMsiEvaluateConditionW:
            return ConditionError;
        case ApiMsiSetPropertyA:
        case ApiMsiSetPropertyW:
        case ApiMsiSetFeatureAttributesA:
        case ApiMsiSetFeatureAttributesW:
        case ApiMsiSetComponentStateA:
        case ApiMsiSetComponentStateW:
        case ApiMsiEnumComponentCostsA:
        case ApiMsiEnumComponentCostsW:
        case ApiMsiVerifyDiskSpace:
        case ApiMsiGetFeatureCostA:
        case ApiMsiGetFeatureCostW:
        case ApiMsiSetInstallLevel:
        case ApiMsiSetFeatureStateA:
        case ApiMsiSetFeatureStateW:
        case ApiMsiSetMode:
        case ApiMsiDoActionA:
        case ApiMsiDoActionW:
        case ApiMsiGetFeatureValidStatesA:
        case ApiMsiGetFeatureValidStatesW:
        case ApiMsiGetFeatureInfoA:
        case ApiMsiGetFeatureInfoW:
        case ApiMsiGetSourcePathA:
        case ApiMsiGetSourcePathW:
        case ApiMsiSetTargetPathA:
        case ApiMsiSetTargetPathW:
        case ApiMsiGetTargetPathA:
        case ApiMsiGetTargetPathW:
            return 50;
        default:
            fail("unsupported scheduled MSI API", id);
        }
    }
    msi_error_begin(id);
    switch (id) {
    case ApiMsiGetLastErrorRecord:
        return msi_last_record();
    case ApiMsiProvideComponentA:
    case ApiMsiProvideComponentW:
        return msi_provide_component(a, id == ApiMsiProvideComponentW);
    case ApiMsiGetFeatureUsageA:
    case ApiMsiGetFeatureUsageW:
    case ApiMsiUseFeatureA:
    case ApiMsiUseFeatureW:
    case ApiMsiUseFeatureExA:
    case ApiMsiUseFeatureExW:
        return msi_feature_usage(id, a);
    case ApiMsiConfigureProductW:
    case ApiMsiConfigureProductA:
    case ApiMsiConfigureProductExW:
    case ApiMsiConfigureProductExA:
        return msi_configure(id, a);
    case ApiMsiVerifyPackageA:
    case ApiMsiVerifyPackageW:
        return msi_verify_package(a[0], id == ApiMsiVerifyPackageW);
    case ApiMsiGetFileHashA:
    case ApiMsiGetFileHashW:
        return msi_file_hash(a, id == ApiMsiGetFileHashW);
    case ApiMsiGetFileVersionA:
    case ApiMsiGetFileVersionW:
        return msi_file_version(a, id == ApiMsiGetFileVersionW);
    case ApiMsiGetLanguage: {
        MsiSession *s = msi_session(a[0]);
        u32 language;
        return s && msi_decimal(msi_get(s, MSI_LITERAL("ProductLanguage")), &language) &&
                       language <= 65535
                   ? language : 0;
    }
    case ApiIbGetFileSha256: {
        if (!inspect_state)
            return 5;
        if (!a[1])
            return 87;
        if ((u32)a[2] < 32)
            return 122;
        Message m = {.op = DigestDisk, .value = a[0]};
        u32 err = rpc(&m);
        if (!err) {
            if (m.n != 32)
                fail("invalid inspection digest size", m.n);
            memcpy(access_at(a[1], 32, W), m.data, 32);
        }
        return err;
    }
    case ApiIbInspectFile:
        return file_link_inventory(a[0], a[1], a[2]);
    case ApiIbInspectMsiBinaryW:
        return msi_link_inventory(a[0], a[1], a[2], a[3]);
    case ApiMsiSetInternalUI:
        return msi_set_internal(a[0], a[1]);
    case ApiMsiSetExternalUIA:
    case ApiMsiSetExternalUIW:
        return msi_set_external(a[0], a[1], a[2], id == ApiMsiSetExternalUIW);
    case ApiMsiSetExternalUIRecord:
        return msi_set_record_ui(a[0], a[1], a[2], a[3]);
    case ApiMsiProcessMessage:
        return msi_notify(a[0], a[1], a[2]);
    case ApiMsiEnumProductsExA:
    case ApiMsiEnumProductsExW:
    case ApiMsiEnumComponentsExA:
    case ApiMsiEnumComponentsExW:
    case ApiMsiEnumClientsExA:
    case ApiMsiEnumClientsExW:
        return msi_enumerate_extended(id, a);
    case ApiMsiOpenProductW:
    case ApiMsiOpenProductA:
        return msi_open_product(a[0], a[1], id == ApiMsiOpenProductW);
    case ApiMsiSetFeatureAttributesA:
    case ApiMsiSetFeatureAttributesW:
        return msi_set_feature_attributes(id, a);
    case ApiMsiGetFeatureValidStatesA:
    case ApiMsiGetFeatureValidStatesW:
        return msi_feature_valid_states(a, id == ApiMsiGetFeatureValidStatesW);
    case ApiMsiGetFeatureInfoW:
    case ApiMsiGetFeatureInfoA:
        return msi_feature_info(a, id == ApiMsiGetFeatureInfoW);
    case ApiMsiGetProductPropertyW:
    case ApiMsiGetProductPropertyA:
        return msi_get_product_property(a, id == ApiMsiGetProductPropertyW);
    case ApiMsiEnumClientsA:
    case ApiMsiEnumClientsW:
    case ApiMsiEnumComponentsA:
    case ApiMsiEnumComponentsW:
    case ApiMsiEnumFeaturesA:
    case ApiMsiEnumFeaturesW:
    case ApiMsiGetProductCodeA:
    case ApiMsiGetProductCodeW:
        return msi_enumerate_links(id, a);
    case ApiMsiQueryComponentStateA:
    case ApiMsiQueryComponentStateW:
    case ApiMsiQueryFeatureStateExA:
    case ApiMsiQueryFeatureStateExW:
        return msi_query_registration(id, a);
    case ApiMsiSourceListEnumMediaDisksA:
    case ApiMsiSourceListEnumMediaDisksW:
        return msi_enum_disks(a, id == ApiMsiSourceListEnumMediaDisksW);
    case ApiMsiSourceListEnumSourcesA:
    case ApiMsiSourceListEnumSourcesW:
    case ApiMsiSourceListGetInfoA:
    case ApiMsiSourceListGetInfoW:
        return msi_source_query(id, a);
    case ApiMsiGetProductInfoExA:
    case ApiMsiGetProductInfoExW:
        return msi_info_extended(id, a);
    case ApiMsiLocateComponentA:
    case ApiMsiLocateComponentW:
    case ApiMsiGetComponentPathExA:
    case ApiMsiGetComponentPathExW:
    case ApiMsiGetComponentPathA:
    case ApiMsiGetComponentPathW:
    case ApiMsiQueryFeatureStateA:
    case ApiMsiQueryFeatureStateW:
        return msi_product_state(id, a);
    case ApiMsiGetTargetPathA:
    case ApiMsiGetTargetPathW:
    case ApiMsiGetSourcePathA:
    case ApiMsiGetSourcePathW:
    case ApiMsiGetFeatureStateA:
    case ApiMsiGetFeatureStateW:
    case ApiMsiGetComponentStateA:
    case ApiMsiGetComponentStateW:
        return cost_query(id, a);
    case ApiMsiSetTargetPathA:
    case ApiMsiSetTargetPathW:
        return msi_set_target(id, a);
    case ApiMsiSetComponentStateA:
    case ApiMsiSetComponentStateW:
        return msi_set_component(id, a);
    case ApiMsiGetFeatureCostA:
    case ApiMsiGetFeatureCostW:
        return msi_feature_cost(id, a);
    case ApiMsiEnumComponentCostsA:
    case ApiMsiEnumComponentCostsW:
        return msi_component_cost(id, a);
    case ApiMsiVerifyDiskSpace:
        return msi_verify_space(a);
    case ApiMsiSetInstallLevel:
    case ApiMsiSetFeatureStateA:
    case ApiMsiSetFeatureStateW:
        return msi_set_choice(id, a);
    case ApiMsiSetMode:
        return msi_set_mode(a[0], a[1], a[2]);
    case ApiMsiGetMode:
        return msi_get_mode(a[0], a[1]);
    }
    if (borrowed_package && (id == ApiMsiSequenceW || id == ApiMsiSequenceA ||
                             (id >= ApiMsiInstallProductW && id <= ApiMsiDoActionA) ||
                             (id >= ApiIbStagePackageFilesW && id <= ApiIbStageSelectedFiles)))
        return 50;
    if (id == ApiMsiSequenceW || id == ApiMsiSequenceA)
        return msi_sequence_api(id, a);
    if ((id >= ApiMsiEnumProductsW && id <= ApiMsiGetProductInfoA) ||
        id == ApiMsiIsProductElevatedA || id == ApiMsiIsProductElevatedW)
        return msi_product_api(id, a);
    if ((id >= ApiMsiInstallProductW && id <= ApiMsiDoActionA) ||
        (id >= ApiIbStagePackageFilesW && id <= ApiIbStageSelectedFiles))
        return msi_action_api(id, a);
    if (id >= ApiMsiOpenDatabaseW && id <= ApiMsiViewClose)
        return msi_database_api(id, a);
    if (id >= ApiMsiGetSummaryInformationW && id <= ApiMsiSummaryInfoGetPropertyA)
        return msi_info_api(id, a);
    if (id >= ApiMsiOpenPackageW && id <= ApiMsiEvaluateConditionA)
        return msi_package_api(id, a);
    u32 handle = a[0], index = a[1];
    MsiObject *o;
    if (id == ApiMsiCreateRecord) {
        if (handle > 65535)
            return 0;
        o = msi_create(MsiRecord, handle);
        return o ? o->token : 0;
    }
    if (id == ApiMsiCloseAllHandles) {
        unsigned n = 0;
        for (unsigned i = 0; i < MsiHandles; i++) {
            o = msi.handles + i;
            if (o->token && o->token != borrowed_package && o->token != msi_ui.borrowed &&
                o->thread == running && msi_lookup(o->token) == o) {
                msi_close_handle(o);
                n++;
            }
        }
        return n;
    }
    o = msi_lookup(handle);
    if (id == ApiMsiCloseHandle) {
        if (!o || o->token == borrowed_package || o->token == msi_ui.borrowed ||
            o->thread != running)
            return 6;
        msi_close_handle(o);
        return 0;
    }
    if (id == ApiMsiFormatRecordW || id == ApiMsiFormatRecordA) {
        MsiSession *session = msi_session(handle);
        if (handle && !session)
            return 6;
        o = msi_lookup(index);
        if (!o || o->kind != MsiRecord)
            return 6;
        return msi_format(session, o, id == ApiMsiFormatRecordW, a[2], a[3]);
    }
    if (!o || o->kind != MsiRecord) {
        if (id == ApiMsiRecordGetFieldCount || id == ApiMsiRecordDataSize)
            return 0;
        if (id == ApiMsiRecordIsNull)
            return 1;
        if (id == ApiMsiRecordGetInteger)
            return MsiNull;
        return 6;
    }
    if (id == ApiMsiRecordClearData) {
        // Release every owned field, including the formatting template.
        // The record keeps its token, field count and table association.
        msi_clear(o);
        return 0;
    }
    MsiCell *p = msi_cell(handle, index);
    switch (id) {
    case ApiMsiRecordGetFieldCount:
        return o->count;
    case ApiMsiRecordIsNull:
        return !p;
    case ApiMsiRecordDataSize:
        return p ? (p->stream || p->size ? p->size : p->length ? p->length : 4) : 0;
    case ApiMsiRecordReadStream:
        return msi_read_stream(o, index, p, a[2], a[3]);
    case ApiMsiRecordSetStreamW:
    case ApiMsiRecordSetStreamA:
        return msi_set_stream(o, index, p, a[2], id == ApiMsiRecordSetStreamW);
    case ApiMsiRecordSetInteger:
        return msi_put(o, index, a[2], 0, 0);
    case ApiMsiRecordGetInteger:
        return msi_integer(p);
    case ApiMsiRecordSetStringA:
    case ApiMsiRecordSetStringW: {
        if (index > o->count)
            return 87;
        unsigned n;
        u32 code = msi_read_text(a[2], id == ApiMsiRecordSetStringW, &n);
        return code ? code : msi_put(o, index, MsiNull, msi.scratch, n);
    }
    case ApiMsiRecordGetStringA:
    case ApiMsiRecordGetStringW: {
        if (p && p->stream)
            return 50;
        unsigned n = msi_text(p, msi.scratch, MsiStringMax);
        if (n > MsiStringMax)
            return 8;
        return msi_copy_field(msi.scratch, n, p ? p->size : 0, id == ApiMsiRecordGetStringW, a[2],
                              a[3]);
    }
    default:
        fail("unsupported Windows Installer call", id);
    }
}

// OS version reporting is process-wide. The application manifest controls
// the Win32 view, not the native NT version or any individual DLL import.
#include "manifest.h"
#include "target.h"
enum {
    VerMinor,
    VerMajor,
    VerBuild,
    VerPlatform,
    VerSPMinor,
    VerSPMajor,
    VerSuite,
    VerProduct,
    NtVersionMismatch = 0xc0000059u
};
typedef struct {
    u32 field[8];
} OperatingVersion;
static const OperatingVersion versions[] = {
    [LegacyApps] = {{2, 6, 9200, 2, 0, 0, 0x100, 1}},
    [Windows81Apps] = {{3, 6, 9600, 2, 0, 0, 0x100, 1}},
    [Windows11Apps] = {{TargetMinor, TargetMajor, TargetBuild, 2, 0, 0, 0x100, 1}}};
static unsigned app_level;
#define VersionMaskFlag (1ul << 63)
static u32 ver_offset(unsigned i, int wide) {
    static const u8 offsets[] = {8, 4, 12, 16, 150, 148, 152, 154};
    return offsets[i] + (i >= VerSPMinor && wide ? 128 : 0);
}
static unsigned ver_width(unsigned i) {
    return i < VerSPMinor ? 4 : i == VerProduct ? 1 : 2;
}
static u32 version_report(u64 dest, int wide, int native) {
    if (!dest)
        return native ? NtFault : (u32)error(87);
    u32 size = load(dest, 4), basic = wide ? 276 : 148;
    int extended = size == basic + 8;
    if (!native && size != basic && !extended)
        return error(122);
    // The reserved byte is not written by RtlGetVersion. The empty CSD
    // string terminates at its first character. Preserve the unused tail.
    const u32 *values = versions[native ? Windows11Apps : app_level].field;
    unsigned length = extended ? basic + 8 - native : 20 + (wide ? 2 : 1);
    u8 *p = access_at(dest, length, W);
    for (unsigned i = 0; i < (extended ? 8u : 4u); i++)
        encode(p + ver_offset(i, wide), ver_width(i), values[i]);
    encode(p + 20, wide ? 2 : 1, 0);
    if (extended && !native)
        p[basic + 7] = 0;
    return !native;
}
static u64 version_mask(u64 value, u32 type, u8 condition) {
    unsigned shift = 0;
    if (!type)
        return value;
    while (type > 1) {
        type >>= 1;
        shift += 3;
    }
    value |= VersionMaskFlag;
    return shift < 64 ? value | (u64)(condition & 7) << shift : value;
}
static int check_component(unsigned condition, u32 have, u32 want) {
    switch (condition) {
    case 1:
        return have == want;
    case 2:
        return have > want;
    case 3:
        return have >= want;
    case 4:
        return have < want;
    case 5:
        return have <= want;
    default:
        return 0;
    }
}
static unsigned ver_condition(u64 mask, unsigned field) {
    if (mask & VersionMaskFlag)
        return (mask >> (3 * field)) & 7;
    // The unmarked format is outside the documented calling convention.
    // Only these three shifts were observed in the single-bit sweep.
    const u8 raw_shifts[] = {2, 4, 16};
    return field <= VerBuild ? (mask >> raw_shifts[field]) & 7 : 0;
}
static u32 version_test(const OperatingVersion *v, const u8 *p, int wide, u32 flags, u64 mask) {
    if (!flags)
        return NtBadParameter;
    // Compare build, platform, suite and product independently. Only
    // selected members of the major/minor/SP tuple participate in ordering.
    const u8 order[] = {VerBuild, VerPlatform, VerProduct, VerSuite,
                        VerMajor, VerMinor,    VerSPMajor, VerSPMinor};
    unsigned inherited = 1;
    for (unsigned j = 0; j < 8; j++) {
        unsigned i = order[j];
        if (!(flags & (1u << i)))
            continue;
        u32 have = v->field[i], want = decode(p + ver_offset(i, wide), ver_width(i));
        unsigned condition = ver_condition(mask, i);
        if (i == VerSuite) {
            if (!want)
                continue;
            if (condition != 6 && condition != 7)
                return NtBadParameter;
            if (condition == 6 ? (have & want) != want : want && !(have & want))
                return NtVersionMismatch;
            continue;
        }
        if (j >= 4) {
            // A non-equality operator selected on an earlier member takes
            // precedence. The last SP component also tests strict equality.
            if (inherited == 1)
                inherited = condition;
            condition = inherited;
            if (have == want && i != VerSPMinor)
                continue;
        }
        if (!check_component(condition, have, want))
            return NtVersionMismatch;
        if (j >= 4)
            break;
    }
    return 0;
}
// One monitor, no per-thread overrides yet. DPI_AWARENESS_CONTEXT is an
// opaque, pointer-sized value. Recognize the documented pseudo-handles.
static int dpi_valid(u64 context) {
    return context >= 0ul - DpiScaled;
}
static u32 dpi_class(u64 context) {
    if (!dpi_valid(context))
        return ~0u;
    unsigned mode = 0ul - context;
    return mode == DpiMonitorV2 || mode == DpiMonitor ? 2 : mode == DpiSystem;
}
static u32 controls_version(u64 address) {
    if (!address || load(address, 4) != 20)
        return 0x80070057u;
    if (app_policy.common_controls != 6)
        return 0x80004001u;
    u8 *info = access_at(address, 20, W);
    encode(info + 4, 4, app_policy.common_controls);
    // DllGetVersion is an interface version independent of the OS
    // build and the version resource. See tests/appsettings.
    encode(info + 8, 4, 16);
    encode(info + 12, 4, 10586);
    encode(info + 16, 4, 2);
    return 0;
}
static u64 os_version_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiGetThreadDpiAwarenessContext:
        return 0ul - process_dpi();
    case ApiAreDpiAwarenessContextsEqual:
        return dpi_valid(a[0]) && a[0] == a[1];
    case ApiGetAwarenessFromDpiAwarenessContext:
        return dpi_class(a[0]);
    case ApiIsValidDpiAwarenessContext:
        return dpi_valid(a[0]);
    case ApiIsProcessDPIAware:
        return !!dpi_class(0ul - process_dpi());
    case ApiDllGetVersion:
        return controls_version(a[0]);
    case ApiGetVersion: {
        const u32 *v = versions[app_level].field;
        return v[VerMajor] | (v[VerMinor] << 8) | (v[VerBuild] << 16);
    }
    case ApiGetVersionExW:
    case ApiGetVersionExA:
    case ApiRtlGetVersion:
        return version_report(a[0], id != ApiGetVersionExA, id == ApiRtlGetVersion);
    case ApiVerSetConditionMask:
        return version_mask(a[0], a[1], a[2]);
    case ApiVerifyVersionInfoW:
    case ApiVerifyVersionInfoA:
    case ApiRtlVerifyVersionInfo: {
        int native = id == ApiRtlVerifyVersionInfo, wide = id != ApiVerifyVersionInfoA;
        if (!a[0])
            return native ? NtFault : (u32)error(87);
        const u8 *p = access_at(a[0], wide ? 284 : 156, R);
        u32 result =
            version_test(&versions[native ? Windows11Apps : app_level], p, wide, a[1], a[2]);
        if (native)
            return result;
        return !result || error(result == NtVersionMismatch ? 1150 : 160);
    }
    default:
        fail("unsupported OS version API", id);
    }
}

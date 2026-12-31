// A virtual display belongs to this session. No host display enumeration,
// names, settings or host device contexts are exposed by these calls.
enum { PrimaryMonitor = 0x08000001, MonitorBase = 40, WorkArea = 48 };
static PopupBox monitor_box(void) {
    return (PopupBox){0, 0, ScreenWidth, ScreenHeight};
}
static PopupBox work_box(void) {
    return (PopupBox){0, 0, WorkWidth, WorkHeight};
}
static int monitor_intersection(u64 addr, PopupBox *out) {
    int x = load(addr, 4), y = load(addr + 4, 4);
    int right = load(addr + 8, 4), bottom = load(addr + 12, 4);
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    if (right > ScreenWidth)
        right = ScreenWidth;
    if (bottom > ScreenHeight)
        bottom = ScreenHeight;
    if (right <= x || bottom <= y)
        return 0;
    *out = (PopupBox){x, y, right - x, bottom - y};
    return 1;
}
static u64 locate_monitor(unsigned id, u64 target, u32 mode) {
    if (mode > 2)
        return error(1004); // ERROR_INVALID_FLAGS
    int match = 0;
    PopupBox box;
    if (id == ApiMonitorFromPoint) {
        match = (u32)target < (u32)ScreenWidth && (target >> 32) < (u32)ScreenHeight;
    } else if (id == ApiMonitorFromRect) {
        if (!target)
            return error(87);
        // Unlike EnumDisplayMonitors, an empty or inverted query
        // rectangle also selects by its upper-left point.
        match =
            monitor_intersection(target, &box) || ((u32)load(target, 4) < (u32)ScreenWidth &&
                                                   (u32)load(target + 4, 4) < (u32)ScreenHeight);
    } else {
        if (!target)
            return mode ? PrimaryMonitor : 0;
        unsigned flags;
        GuestWindow *w = local_window(target);
        if (!w && target != DesktopHandle) {
            WindowSnapshot peer;
            if (!snapshot_popup(target, &peer))
                return 0;
            box = peer.style & MinimizedStyle ? peer.saved.normal_box : peer.box;
        } else if (w && !w->parent && (w->style & MinimizedStyle))
            box = w->saved.normal_box;
        else if (!inspect_popup(target, &box, &flags))
            return 0;
        match = box.x < ScreenWidth && box.y < ScreenHeight && box.x + (int)box.w > 0 &&
                box.y + (int)box.h > 0;
    }
    return match || mode ? PrimaryMonitor : 0;
}
#include "displaymode.h"
static int monitor_info(u64 handle, u64 out, int wide) {
    if (handle != PrimaryMonitor)
        return error(1461);
    if (!out)
        return error(87);
    unsigned bytes = load(out, 4), unit = wide ? 2 : 1;
    if (bytes != MonitorBase && bytes != MonitorBase + unit * 32)
        return error(87);
    u8 *p = access_at(out, bytes, W);
    write_box(out + 4, monitor_box());
    write_box(out + 20, work_box());
    encode(p + 36, 4, 1);
    if (bytes > MonitorBase)
        display_text(p + MonitorBase, unit, adapter_name);
    return 1;
}
static u64 monitor_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiMonitorFromPoint:
    case ApiMonitorFromRect:
    case ApiMonitorFromWindow:
        return locate_monitor(id, a[0], a[1]);
    case ApiGetMonitorInfoA:
    case ApiGetMonitorInfoW:
        return monitor_info(a[0], a[1], id == ApiGetMonitorInfoW);
    case ApiEnumDisplayDevicesA:
    case ApiEnumDisplayDevicesW:
        return enum_device(a, id == ApiEnumDisplayDevicesW ? 2 : 1);
    case ApiEnumDisplaySettingsA:
    case ApiEnumDisplaySettingsW:
        return enum_mode(a, id == ApiEnumDisplaySettingsW ? 2 : 1, 0);
    case ApiEnumDisplaySettingsExA:
    case ApiEnumDisplaySettingsExW:
        return enum_mode(a, id == ApiEnumDisplaySettingsExW ? 2 : 1, 1);
    case ApiSystemParametersInfoW:
        if ((u32)a[0] != WorkArea || (u32)a[3])
            return error(50);
        if (!a[2])
            return error(87);
        write_box(a[2], work_box());
        return 1;
    case ApiEnumDisplayMonitors: {
        if (a[0])
            return error(50);
        if (!window_callback(a[2]))
            return 0;
        PopupBox screen = monitor_box();
        if (a[1] && !monitor_intersection(a[1], &screen))
            return 1;
        u64 rect = (reg[arm ? 31 : 4] - 16) & ~7ul;
        write_box(rect, screen);
        return !!(u32)call_guest4(a[2], PrimaryMonitor, 0, rect, a[3]);
    }
    default:
        fail("unsupported display call", id);
    }
}

#include "gdiobjects.h"
#include "fontapi.h"
#include "gditext.h"
#include "dibdraw.h"
#include "drawtext.h"
#include "exttext.h"
#include "scale.h"
#include "dibrows.h"
#include "dibpaint.h"
#include "gradient.h"
#include "icon.h"
// Device capabilities describe the display backing the DC. Selecting a
// monochrome bitmap into a memory DC does not change the device format.
static u32 display_caps(ContextDC *dc, int index) {
    if (!dc)
        return error(InvalidHandle);
    switch (index) {
    case 2:  // TECHNOLOGY = DT_RASDISPLAY
    case 14: // PLANES
        return 1;
    case 8:
    case 118:
        return ScreenWidth;
    case 10:
    case 117:
        return ScreenHeight;
    case 12:
        return AdapterDepth;
    case 24: // NUMCOLORS for a true-colour device
        return 0xffffffffu;
    case 88:
    case 90:
        return LogicalDpi;
    case 116: // VREFRESH = device default
        return AdapterRefresh;
    default:
        return error(50);
    }
}
static u64 graphics_api(unsigned id, const u64 *a) {
    retire_contexts();
    // A drawing operation may modify DIB bytes without going through
    // resolve_address. Drop this thread's exclusive monitor at the API.
    exclusive_bytes = 0;
    ContextDC *dc = dc_by_id(a[0]);
    switch (id) {
    case ApiCreateFontIndirectA:
    case ApiCreateFontIndirectW:
        return create_font(a, 1, id == ApiCreateFontIndirectW);
    case ApiCreateFontA:
    case ApiCreateFontW:
        return create_font(a, 0, id == ApiCreateFontW);
    case ApiCreateICA:
    case ApiCreateICW:
    case ApiCreateDCA:
    case ApiCreateDCW:
        return display_dc(id, a);
    case ApiGetDeviceCaps:
        return display_caps(dc, (int)a[1]);
    case ApiGdiFlush:
        // Memory DC writes are synchronous. Only the UI thread can
        // have recorded outstanding commands for a displayed window.
        if (running != window.owner)
            return 1;
        return flush_draw();
    case ApiGdiGetBatchLimit:
        return batch_limit();
    case ApiGdiSetBatchLimit: {
        unsigned previous = batch_limit();
        if (running == window.owner)
            flush_draw();
        batch_limits[running] = a[0];
        return previous;
    }
    case ApiCreateCompatibleDC:
        return compatible_dc(a[0]);
    case ApiCreateBitmap:
        return create_bitmap(a);
    case ApiCreateIcon:
        return create_icon(a);
    case ApiCreateIconIndirect:
        return indirect_icon(a[0]);
    case ApiCopyIcon:
    case ApiDestroyIcon:
    case ApiGetIconInfo:
        return icon_handle(id, a);
    case ApiCreateCompatibleBitmap:
        return compatible_bitmap(dc, (int)a[1], (int)a[2]);
    case ApiGetDIBits:
    case ApiSetDIBits:
        return transfer_rows(dc, a, id == ApiGetDIBits);
    case ApiCreateDIBSection:
        return create_dib(a);
    case ApiDeleteDC:
        if (!dc || dc->screen || dc->kind == DcCommon)
            return error(InvalidHandle);
        retire_dc(dc);
        return 1;
    case ApiGetObjectType:
        if (dc)
            return dc->screen || dc->kind ? ObjDC : ObjMemory;
        if (a[0] == MonoPixel)
            return ObjBitmap;
        if (font_by_id(a[0]))
            return ObjFont;
        if (brush_by_id(a[0]))
            return ObjBrush;
        return issued_type(a[0]);
    case ApiGetObjectA:
    case ApiGetObjectW: {
        const LogicalFont *font = font_by_id(a[0]);
        return font ? describe_font(font, (int)a[1], a[2], id == ApiGetObjectW)
                    : describe_gdi(a[0], (int)a[1], a[2]);
    }
    case ApiGetSysColor:
    case ApiGetSysColorBrush: {
        const ColorBrush *bg = system_paint((u32)a[0]);
        return !bg ? 0 : id == ApiGetSysColor ? bg->value : bg->id;
    }
    case ApiGetStockObject:
        if (stock_font((u32)a[0]))
            return StockFontBase + (u32)a[0];
        return (u32)a[0] <= 5 ? WhiteBrush + (u32)a[0] : error(50);
    case ApiCreateSolidBrush:
        return new_brush(a[0]);
    case ApiDeleteObject:
        return remove_gdi(a[0]);
    }
    if (!dc) {
        if (id == ApiGetTextCharset || id == ApiGetTextCharsetInfo) {
            error(InvalidHandle);
            return DefaultCharset;
        }
        if (id == ApiSetTextAlign || id == ApiGetTextAlign) {
            error(InvalidHandle);
            return 0xffffffffu;
        }
        if (id == ApiGetStretchBltMode)
            return 0;
        if (id == ApiGetBrushOrgEx)
            return error(87);
        if (id == ApiGetPixel || id == ApiSetPixel || id == ApiGetTextColor ||
            id == ApiGetBkColor || id == ApiSetTextColor || id == ApiSetBkColor)
            return 0xffffffffu;
        return error(InvalidHandle);
    }
    // This station only grants desktop metadata. Keep the set of
    // operations explicit, including when new drawing APIs are added.
    if (dc->kind) {
        switch (id) {
        case ApiSelectObject:
            if (!font_by_id(a[1]))
                return error(5);
            break;
        case ApiSaveDC:
        case ApiRestoreDC:
        case ApiGetTextFaceA:
        case ApiGetTextFaceW:
        case ApiGetCurrentObject:
        case ApiGetCharWidthA:
        case ApiGetCharWidthW:
        case ApiGetCharWidth32A:
        case ApiGetCharWidth32W:
        case ApiGetCharWidthFloatA:
        case ApiGetCharWidthFloatW:
        case ApiGetCharABCWidthsA:
        case ApiGetCharABCWidthsW:
        case ApiGetCharABCWidthsFloatA:
        case ApiGetCharABCWidthsFloatW:
        case ApiGetTextExtentPointA:
        case ApiGetTextExtentPointW:
        case ApiGetTextExtentExPointA:
        case ApiGetTextExtentExPointW:
        case ApiGetTextCharset:
        case ApiGetTextCharsetInfo:
        case ApiGetTextExtentPoint32A:
        case ApiGetTextExtentPoint32W:
        case ApiGetTextMetricsA:
        case ApiGetTextMetricsW:
        case ApiGetBkMode:
        case ApiSetBkMode:
        case ApiGetBkColor:
        case ApiSetBkColor:
        case ApiGetTextColor:
        case ApiSetTextColor:
        case ApiGetClipBox:
        case ApiPtVisible:
        case ApiGetStretchBltMode:
        case ApiSetStretchBltMode:
        case ApiGetCurrentPositionEx:
        case ApiMoveToEx:
        case ApiGetTextAlign:
        case ApiSetTextAlign:
        case ApiGetBrushOrgEx:
        case ApiSetBrushOrgEx:
            break;
        case ApiGetPixel:
        case ApiSetPixel:
            error(5);
            return 0xffffffffu;
        default:
            return error(5);
        }
    }
    if (dc->screen && running != window.owner) {
        error(5);
        if (id == ApiSetTextAlign || id == ApiGetTextAlign)
            return 0xffffffffu;
        return id == ApiGetTextCharset || id == ApiGetTextCharsetInfo ? DefaultCharset : 0;
    }
    switch (id) {
    case ApiSaveDC:
        return save_state_dc(dc);
    case ApiRestoreDC:
        return restore_state_dc(dc, (int)a[1]);
    case ApiDrawIcon:
    case ApiDrawIconEx:
        return draw_icon(dc, a, id == ApiDrawIconEx);
    case ApiSelectObject:
        return select_gdi(dc, a[1]);
    case ApiGetCurrentObject:
        if ((u32)a[1] == ObjFont)
            return dc->font;
        if ((u32)a[1] == ObjBrush)
            return dc->brush;
        if ((u32)a[1] == ObjBitmap && !dc->screen && !dc->kind)
            return dc_bitmap(dc);
        return error(50);
    case ApiGetTextAlign:
        return dc->alignment;
    case ApiSetTextAlign:
        return set_text_align(dc, a[1]);
    case ApiExtTextOutA:
    case ApiExtTextOutW:
        return extended_text(dc, a, id == ApiExtTextOutW);
    case ApiTextOutA:
    case ApiTextOutW:
        return dc_text(dc, a, id == ApiTextOutW);
    case ApiGetTextExtentPointA:
    case ApiGetTextExtentPointW:
    case ApiGetTextExtentPoint32A:
    case ApiGetTextExtentPoint32W:
        return bitmap_extent(dc->scale, a,
                             id == ApiGetTextExtentPoint32W || id == ApiGetTextExtentPointW, 0);
    case ApiGetTextExtentExPointA:
    case ApiGetTextExtentExPointW:
        return bitmap_extent(dc->scale, a, id == ApiGetTextExtentExPointW, 1);
    case ApiGetCharWidthA:
    case ApiGetCharWidthW:
    case ApiGetCharWidth32A:
    case ApiGetCharWidth32W:
    case ApiGetCharWidthFloatA:
    case ApiGetCharWidthFloatW:
    case ApiGetCharABCWidthsA:
    case ApiGetCharABCWidthsW:
    case ApiGetCharABCWidthsFloatA:
    case ApiGetCharABCWidthsFloatW:
        return bitmap_widths(dc->scale, a, id);
    case ApiGetTextCharset:
        return bitmap_charset(0, 0);
    case ApiGetTextCharsetInfo:
        return bitmap_charset(a[1], a[2]);
    case ApiGetTextMetricsA:
    case ApiGetTextMetricsW:
        return bitmap_metrics(dc->scale, a[1], id == ApiGetTextMetricsW);
    case ApiGetTextFaceA:
    case ApiGetTextFaceW:
        return current_face((int)a[1], a[2], id == ApiGetTextFaceW);
    case ApiDrawTextA:
    case ApiDrawTextW:
    case ApiDrawTextExA:
    case ApiDrawTextExW:
        return formatted_text(dc, a, id == ApiDrawTextW || id == ApiDrawTextExW,
                              id == ApiDrawTextExW || id == ApiDrawTextExA);
    case ApiSetBkMode:
    case ApiGetBkMode: {
        unsigned old = dc->mode;
        if (id == ApiSetBkMode) {
            if ((u32)a[1] != 1 && (u32)a[1] != 2)
                return 0;
            dc->mode = a[1];
        }
        return old;
    }
    case ApiSetBkColor:
    case ApiSetTextColor:
    case ApiGetTextColor:
    case ApiGetBkColor: {
        u32 *color =
            (id == ApiSetTextColor || id == ApiGetTextColor) ? &dc->foreground : &dc->background;
        u32 old = *color;
        if (id == ApiSetTextColor || id == ApiSetBkColor) {
            if ((u32)a[1] > 0xffffff)
                fail("unsupported palette color", a[1]);
            *color = a[1];
        }
        return old;
    }
    case ApiGetClipBox:
        write_rect(a[1], dc->clip);
        return dc->clip >> 48;
    case ApiPtVisible:
        return dc_visible(dc, a[1], a[2]);
    case ApiGetPixel:
    case ApiSetPixel:
    case ApiSetPixelV:
        return dc_pixel(dc, a[1], a[2], a[3], id);
    case ApiFillRect: {
        const u8 *p = access_at(a[1], 16, R);
        long x = (int)decode(p, 4), y = (int)decode(p + 4, 4);
        const ColorBrush *brush = system_paint(a[2] - 1);
        return brush_area(dc, x, y, (int)decode(p + 8, 4) - x, (int)decode(p + 12, 4) - y,
                          brush ? brush : brush_by_id(a[2]));
    }
    case ApiGetStretchBltMode:
        return dc->stretch;
    case ApiSetStretchBltMode: {
        unsigned old = dc->stretch;
        dc->stretch = (u32)a[1];
        return old;
    }
    case ApiGetCurrentPositionEx:
    case ApiMoveToEx:
    case ApiGetBrushOrgEx:
    case ApiSetBrushOrgEx: {
        int brush = id == ApiGetBrushOrgEx || id == ApiSetBrushOrgEx;
        int *x = brush ? &dc->brush_x : &dc->current_x;
        int *y = brush ? &dc->brush_y : &dc->current_y;
        int setting = id == ApiSetBrushOrgEx || id == ApiMoveToEx;
        u64 p = a[setting ? 3 : 1];
        if (p) {
            u8 *point = access_at(p, 8, W);
            encode(point, 4, *x);
            encode(point + 4, 4, *y);
        } else if (!setting)
            return error(87);
        if (setting) {
            *x = a[1];
            *y = a[2];
        }
        return 1;
    }
    case ApiGdiGradientFill:
    case ApiGradientFill:
        return draw_gradient(dc, a);
    case ApiSetDIBitsToDevice:
    case ApiStretchDIBits:
        return paint_dib(id, dc, a);
    case ApiStretchBlt:
    case ApiAlphaBlend:
    case ApiGdiAlphaBlend:
    case ApiTransparentBlt:
    case ApiGdiTransparentBlt:
        return scaled_transfer(id, dc, a, 0);
    case ApiPatBlt:
    case ApiBitBlt:
        return transfer_dc(dc, a, id == ApiPatBlt);
    default:
        fail("unsupported GDI operation", id);
    }
}

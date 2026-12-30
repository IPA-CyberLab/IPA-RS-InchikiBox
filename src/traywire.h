#include "geometry.h"
// The worker sends two precomposited 16x16 RGB tiles (idle and hover).
// No pointer, image handle, arbitrary rectangle or rendition code crosses
// to the broker. A full label is 128 UTF-16 units including terminator.
enum {
    TrayAdd,
    TrayChange,
    TrayRemove,
    TrayFocus,
    TrayVersion,
    TrayRect,
    TrayMessage = 1,
    TrayPicture = 2,
    TrayTip = 4,
    TrayState = 8,
    TrayInfo = 16,
    TrayRealtime = 64,
    TrayShowTip = 128,
    TrayFields =
        TrayMessage | TrayPicture | TrayTip | TrayState | TrayInfo | TrayRealtime | TrayShowTip,
    TrayTitleUnits = 64,
    TrayInfoUnits = 256,
    TrayInfoBytes = 2 * (TrayTitleUnits + TrayInfoUnits),
    TrayHeader = 16,
    TrayUnits = 128,
    TrayEdge = IconPixels96 / 2,
    TraySize = 3 * TrayEdge * TrayEdge,
    TrayTile = TrayHeader + TrayUnits * 2,
    TrayPacket = TrayTile + 2 * TraySize,
    TrayWireLimit = TrayPacket + TrayInfoBytes,
    TrayPadding = 6,
    TrayCell = TrayEdge + 2 * TrayPadding,
    TrayGap = 8,
    TraySlots = ClientLimit * 2,
    TrayBase = 0x17364c,
    TrayOver = 0x285974
};
_Static_assert(TrayWireLimit <= FileBytes, "tray wire bound");
// A notification follows the last referenced field. Its data never
// contains an HICON, guest address, timing value or screen coordinates.
static unsigned tray_prefix(unsigned flags) {
    return flags & TrayPicture ? TrayPacket : flags & TrayTip ? TrayTile : TrayHeader;
}

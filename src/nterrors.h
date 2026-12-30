#pragma once
#include "fileerrors.h"
// Status values returned by the supported native paths. A failed broker
// request has a Win32 error, even for a user-mode ntdll caller.
#include "ntstatus.h"
static inline u32 native_error(u32 err) {
    switch (err) {
    case 1:
        return 0xc0000010u;
    case DeletePending:
        return 0xc0000056u;
    case CannotDelete:
        return 0xc0000121u;
    case FileIsDirectory:
        return 0xc00000bau;
    case 267:
        return 0xc0000103u;
    case 206:
        return 0xc0000106u;
    case 2:
        return 0xc0000034u;
    case 3:
        return NtBadPath;
    case 4:
        return NtTooManyHandles;
    case 5:
        return NtAccessDenied;
    case 6:
        return NtBadHandle;
    case 8:
        return NtInsufficientResources;
    case 298:
        return 0xc0000047u;
    case 32:
        return 0xc0000043u;
    case 33:
        return 0xc0000054u;
    case 158:
        return 0xc000007eu;
    case 50:
        return NtUnsupported;
    case 80:
    case 183:
        return 0xc0000035u;
    case 87:
        return NtBadParameter;
    case 112:
        return NtFull;
    case 123:
        return NtBadName;
    case 1224:
        return 0xc0000243u;
    default:
        fail("NT broker error", err);
    }
}

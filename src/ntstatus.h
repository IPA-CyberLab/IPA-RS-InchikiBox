#pragma once
enum {
    NtAccessDenied = 0xc0000022u,
    NtNoMemory = 0xc0000017u,
    NtTypeMismatch = 0xc0000024u,
    NtInsufficientResources = 0xc000009au,
    NtInternalError = 0xc00000e5u,
    NtTooManyHandles = 0xc000011fu,
    NtNoYield = 0x40000024u,
    NtBadHandle = 0xc0000008u,
    NtBadParameter = 0xc000000du,
    NtFault = 0xc0000005u,
    NtUnsupported = 0xc00000bbu,
    NtBadName = 0xc0000033u,
    NtBadPath = 0xc000003au,
    NtEof = 0xc0000011u,
    NtFull = 0xc000007fu,
    NtShort = 0xc0000004u
};

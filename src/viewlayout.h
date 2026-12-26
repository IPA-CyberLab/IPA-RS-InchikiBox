#pragma once
// Windows allocation alignment and the interpreter's maximum single transfer.
enum { ViewCount = 8, ViewStep = 65536, ViewTransfer = 32, SectionLimit = 8, ViewPage = 4096 };
#define VIEW_BASE (STACK + 0x800000ul)
#define VIEW_SPAN (ViewCount * ViewStep)

#pragma once
// Broker-private file errors without a Win32 equivalent in this protocol.
enum { FileIsDirectory = 0x10001, DeletePending, CannotDelete };

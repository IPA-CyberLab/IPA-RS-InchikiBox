#include "fileerrors.h"
// The broker resolves RootDirectory in the requesting process. A relative
// name has already passed the same component checks as an absolute name.
enum {
    AcceptDirectory = 8,
    RequireDirectory = 16,
    NativeOpen = 32,
    OverlappedOpen = 64,
    CreateReadOnly = 128,
    CreateWithData = 256,
    CreateHidden = 512,
    CreateSystem = 1024,
    OpenDeleteOnClose = 2048,
    CreationAttributes = CreateReadOnly | CreateHidden | CreateSystem
};
// Synchronous, non-inheritable CREATE_ALWAYS with zero sharing, the
// ordinary GENERIC_WRITE and FILE_READ_ATTRIBUTES mask, and initial data.
enum { InitialAccess = 0x120196 };
static u32 relative_file(unsigned owner, Name *name, u64 root) {
    if (!root)
        return 0;
    Handle *dir = lookup(owner, root);
    if (!dir || !dir->file)
        return 6;
    if (!dir->file->directory)
        return 3;
    if (dir->file->pending)
        return 5;
    unsigned prefix = units(&dir->file->name), len = units(name);
    if (!len)
        return 123;
    if (!prefix)
        return 0;
    if (prefix + len + 1 >= NameUnits)
        return 206;
    memmove(name->ch + prefix + 1, name->ch, (len + 1) * 2);
    memcpy(name->ch, dir->file->name.ch, prefix * 2);
    name->ch[prefix] = '\\';
    return 0;
}

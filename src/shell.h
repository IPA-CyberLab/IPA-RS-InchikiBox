// The registered folders are guest paths, not redirects to host storage.
// The fields follow the published KNOWNFOLDERID and legacy CSIDL values.
#include "guestnames.h"
#include "taskmem.h"
typedef struct {
    u32 first;
    u16 second, third;
    u64 tail;
    unsigned legacy;
    const u16 *path;
    unsigned bytes;
} ShellFolder;
enum {
    FolderCreate = 0x8000,
    FolderNoVerify = 0x4000,
    FolderDefault = 0x400,
    FolderNoAlias = 0x1000,
    NoLegacy = 0xffff,
    ShellArgument = 0x80070057u,
    ShellFailure = 0x80004005u
};
#define KNOWN(a, b, c, d, id, value)                                                               \
    { a, b, c, d, id, value, sizeof(value) - 2 }
// clang-format off
static const ShellFolder known_folders[]={
    KNOWN(0x5e6c858f,0x0e22,0x4760,0x9afeea3317b67173ul,0x28,GUEST_PROFILE),
    KNOWN(0xb4bfcc3a,0xdb2c,0x424c,0xb0297fe99a87c641ul,0x10,GUEST_PROFILE u"\\Desktop"),
    KNOWN(0xfdd39ad0,0x238f,0x46af,0xadb46c85480369c7ul,0x05,GUEST_PROFILE u"\\Documents"),
    KNOWN(0x374de290,0x123f,0x4565,0x916439c4925e467bul,NoLegacy,GUEST_PROFILE u"\\Downloads"),
    KNOWN(0x1777f761,0x68ad,0x4d8a,0x87bd30b759fa33ddul,0x06,GUEST_PROFILE u"\\Favorites"),
    KNOWN(0x3eb685db,0x65f9,0x4cf6,0xa03ae3ef65729f3dul,0x1a,GUEST_APPDATA),
    KNOWN(0xf1b32785,0x6fba,0x4fcf,0x9d557b8e7f157091ul,0x1c,GUEST_LOCALAPPDATA),
    KNOWN(0xa520a1a4,0x1780,0x4ff6,0xbd18167343c5af16ul,NoLegacy,GUEST_PROFILE u"\\AppData\\LocalLow"),
    KNOWN(0x4bd8d571,0x6d19,0x48d3,0xbe97422220080e43ul,0x0d,GUEST_PROFILE u"\\Music"),
    KNOWN(0x18989b1d,0x99b5,0x455b,0x841cab7c74e4ddfcul,0x0e,GUEST_PROFILE u"\\Videos"),
    KNOWN(0x33e28130,0x4e1e,0x4676,0x835a98395c3bc3bbul,0x27,GUEST_PROFILE u"\\Pictures"),
    KNOWN(0xb7bede81,0xdf94,0x4682,0xa7d857a52620b86ful,NoLegacy,GUEST_PROFILE u"\\Pictures\\Screenshots"),
    KNOWN(0x56784854,0xc6cb,0x462b,0x816988e350acb882ul,NoLegacy,GUEST_PROFILE u"\\Contacts"),
    KNOWN(0xbfb9d5e0,0xc6a9,0x404c,0xb2b2ae6db6af4968ul,NoLegacy,GUEST_PROFILE u"\\Links"),
    KNOWN(0x4c5c32ff,0xbb9d,0x43b0,0xb5b42d72e54eaaa4ul,NoLegacy,GUEST_PROFILE u"\\Saved Games"),
    KNOWN(0xae50c081,0xebd2,0x438a,0x86558a092e34987aul,0x08,GUEST_APPDATA u"\\Microsoft\\Windows\\Recent"),
    KNOWN(0x8983036c,0x27c0,0x404b,0x8f08102d10dcfd74ul,0x09,GUEST_APPDATA u"\\Microsoft\\Windows\\SendTo"),
    KNOWN(0xa63293e8,0x664e,0x48db,0xa079df759e0509f7ul,0x15,GUEST_APPDATA u"\\Microsoft\\Windows\\Templates"),
    KNOWN(0xf38bf404,0x1d43,0x42f2,0x930567de0b28fc23ul,0x24,GUEST_WINDOWS),
    KNOWN(0x1ac14e77,0x02e7,0x4e5d,0xb7442eb1ae5198b7ul,0x25,GUEST_SYSTEM),
    KNOWN(0x0ac0837c,0xbbf8,0x452a,0x850d79d08e667ca7ul,0x11,u"")
};
// clang-format on
#undef KNOWN
static const ShellFolder *shell_known(u64 id) {
    if (!id)
        return 0;
    const u8 *raw = access_at(id, 16, R);
    // The last 8 bytes are an array, unlike the first three LE integers.
    u64 tail = 0;
    for (unsigned i = 8; i < 16; ++i)
        tail = (tail << 8) | raw[i];
    for (unsigned i = 0; i < sizeof known_folders / sizeof known_folders[0]; ++i) {
        const ShellFolder *folder = &known_folders[i];
        if (folder->first == decode(raw, 4) && folder->second == decode(raw + 4, 2) &&
            folder->third == decode(raw + 6, 2) && folder->tail == tail)
            return folder;
    }
    return 0;
}
static const ShellFolder *shell_csidl(unsigned id) {
    if (!id)
        id = 0x10;
    if (id == 0xc)
        id = 5;
    for (unsigned i = 0; i < sizeof known_folders / sizeof known_folders[0]; ++i)
        if (known_folders[i].legacy == id)
            return &known_folders[i];
    return 0;
}
// Return the Win32 error directly, including any broker-side failures.
static u32 shell_directory(const Name *name) {
    Message m = {.op = AttributesDisk};
    put_path(&m, name);
    u32 flags = rpc(&m);
    if (flags == 0xffffffffu)
        return last_error;
    return flags & 16 ? 0 : 267;
}
static u32 shell_tree(const Name *name, int allow_existing) {
    // Validate the entire path before this walk. Every CreateFolder is an
    // independent, bounded operation. A failed leaf may leave its parents.
    if (!name->ch[0])
        return allow_existing ? 0 : 183;
    Name parent = *name;
    for (unsigned i = 0; i < NameUnits; ++i) {
        if (name->ch[i] && name->ch[i] != '\\')
            continue;
        parent.ch[i] = 0;
        Message m = {.op = CreateFolder};
        put_path(&m, &parent);
        if (!rpc(&m)) {
            u32 status = last_error;
            if (status != 183 || (!name->ch[i] && !allow_existing))
                return status;
            status = shell_directory(&parent);
            if (status)
                return status;
        }
        if (!name->ch[i])
            return 0;
        parent.ch[i] = '\\';
    }
    return 206;
}
static u32 shell_create(int wide, const u64 *a) {
    if (!a[1])
        return 87;
    if (a[0])
        return 50; // no UI for a failing visibility check
    u32 inherit;
    if (!default_security(a[2], &inherit))
        return last_error;
    u16 raw[260];
    u64 ptr = a[1];
    unsigned bytes;
    if (!guest_text(&ptr, wide, (u8 *)raw, sizeof raw, &bytes))
        return last_error;
    if (bytes < 6 || raw[1] != ':' || (raw[2] != '\\' && raw[2] != '/'))
        return 161;
    ResolvedPath path;
    if (!resolve_counted((u8 *)raw, bytes, 0, &path))
        return last_error;
    return shell_tree(&path.relative, 0);
}
static u32 folder_result(const ShellFolder *folder, u32 flags, u64 token, int known) {
    if (!folder)
        return known ? 0x80070002u : ShellArgument;
    if (flags & ~(FolderCreate | FolderNoVerify | FolderDefault | FolderNoAlias))
        return ShellArgument;
    if (token)
        return 0x80070006u;
    if (!folder->bytes)
        return ShellFailure;
    if (folder->legacy == 0x24 || folder->legacy == 0x25)
        return 0;
    if ((flags & FolderNoVerify) && !(flags & FolderCreate))
        return 0;
    ResolvedPath path;
    if (!resolve_counted((const u8 *)folder->path, folder->bytes, 0, &path))
        return 0x80070000u | last_error;
    u32 err =
        flags & FolderCreate ? shell_tree(&path.relative, 1) : shell_directory(&path.relative);
    return err ? 0x80070000u | err : 0;
}
static u32 shell_api(unsigned id, const u64 *a) {
    if (id == ApiSHCreateDirectoryExW || id == ApiSHCreateDirectoryExA)
        return shell_create(id == ApiSHCreateDirectoryExW, a);
    if (id == ApiSHGetKnownFolderPath) {
        if (!a[3])
            return ShellArgument;
        const ShellFolder *folder = shell_known(a[0]);
        save(a[3], 8, 0);
        if (!a[0])
            return ShellArgument;
        u32 hr = folder_result(folder, (u32)a[1], a[2], 1);
        if (hr)
            return hr;
        unsigned bytes = folder->bytes + 2;
        u64 path = task_alloc(bytes);
        if (!path)
            return 0x8007000eu;
        memcpy(access_at(path, bytes, W), folder->path, bytes);
        save(a[3], 8, path);
        return 0;
    }
    int special = id == ApiSHGetSpecialFolderPathW || id == ApiSHGetSpecialFolderPathA;
    if (!special && id != ApiSHGetFolderPathW && id != ApiSHGetFolderPathA)
        fail("shell API", id);
    int wide = id == ApiSHGetSpecialFolderPathW || id == ApiSHGetFolderPathW;
    u64 out = special ? a[1] : a[4];
    if (!out)
        return special ? 0 : ShellArgument;
    // Failed CSIDL queries leave the output string intact.
    u32 code = special ? (u32)a[2] : (u32)a[1];
    u32 flags = code & ~0xffu;
    if (special && (u32)a[3])
        flags |= FolderCreate;
    if (!special && (u32)a[3] > 1)
        return ShellArgument;
    const ShellFolder *folder = shell_csidl(code & 0xff);
    u32 hr = folder_result(folder, flags, special ? 0 : a[2], 0);
    if (hr)
        return special ? 0 : hr;
    u32 n = text_result((const u8 *)folder->path, folder->bytes, wide, out, 260, 0);
    if (!n || n >= 260)
        return special ? 0 : 0x8007007au;
    return special ? 1 : 0;
}

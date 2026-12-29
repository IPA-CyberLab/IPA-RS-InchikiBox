// Protect only objects that are being created in this very transaction.
// All references, sizes, ACLs and duplicates are checked again at commit.
enum { SecureService = 1, SecureDirectory, SecureFile };
static u32 deploy_rights(ScRecord *service, unsigned first, const u8 *data, unsigned available,
                         unsigned *consumed) {
    if (available < 4)
        return 13;
    unsigned size = decode(data, 2), count = decode(data + 2, 2), pos = 4;
    if (size < 4 || size > available || !count || count > FileCount + 1)
        return 13;
    for (unsigned i = 0; i < count; ++i) {
        if (size - pos < 8)
            return 13;
        unsigned tag = decode(data + pos, 2), path = decode(data + pos + 2, 2);
        unsigned control = tag & FileDaclAutoInherited;
        unsigned kind = tag & ~FileDaclAutoInherited;
        unsigned dacl = decode(data + pos + 4, 2), sacl = decode(data + pos + 6, 2);
        pos += 8;
        if (!dacl || path + dacl + sacl > size - pos)
            return 13;
        const u8 *acl = data + pos + path;
        if (kind == SecureService) {
            if (control || path || service->protection.dacl || !sc_acl_valid(acl, dacl, sacl))
                return 1336;
            service->protection.dacl = dacl;
            service->protection.sacl = sacl;
            memcpy(service->protection.data, acl, dacl + sacl);
        } else {
            Name name = {0};
            if ((kind != SecureFile && kind != SecureDirectory) || sacl ||
                !disk_name(&name, data + pos, path, 0))
                return 13;
            MemoryFile *target = find_disk(&name);
            if (!target || target < files + first || target->pending ||
                target->acl.control || !!target->directory != (kind == SecureDirectory))
                return 5;
            u32 status = file_acl_check(acl, dacl);
            if (status)
                return status;
            target->acl.control = FileDaclPresent | FileDaclProtected | FileSystemOwner | control;
            target->acl.size = dacl;
            memcpy(target->acl.data, acl, dacl);
        }
        pos += path + dacl + sacl;
    }
    if (pos != size)
        return 13;
    // The file manifest is ordered parent before child. Only fresh
    // objects are touched. Existing folders cannot receive new grants.
    for (unsigned i = first; i < file_count; ++i) {
        MemoryFile *f = files + i;
        u32 err = inherit_acl(&f->acl, &f->name, f->directory, 1);
        if (err)
            return err;
    }
    *consumed = size;
    return 0;
}

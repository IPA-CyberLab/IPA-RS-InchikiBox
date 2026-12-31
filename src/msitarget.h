// A path edit changes the package session, never the read-only database,
// drive mapping or broker policy. Check existing directories via the
// same metadata channel as GetFileAttributes. Missing leaves are allowed.
static u32 msi_target_status(Name path) {
    for (;;) {
        Message lookup = {.op = AttributesDisk};
        put_path(&lookup, &path);
        unsigned attr = rpc(&lookup);
        if (attr != ~0u) {
            if (!(attr & 16))
                return 267;
            return (attr & 1) ? 5 : 0;
        }
        if (!path.ch[0] || (lookup.error != 2 && lookup.error != 3))
            return lookup.error ? lookup.error : 13;
        path = parent_name(&path);
    }
}
// Costed paths are canonical and end in a separator. A string prefix
// therefore matches complete components only, including equivalent paths.
static int msi_target_below(const MsiDirectoryCost *base, const MsiDirectoryCost *dir) {
    if (!base->target_units || base->target_units > dir->target_units)
        return 0;
    for (unsigned i = 0; i < base->target_units; ++i)
        if (disk_fold(base->target[i]) != disk_fold(dir->target[i]))
            return 0;
    return 1;
}
static __attribute__((noinline)) u32 msi_set_target(unsigned id, const u64 *a) {
    MsiSession *s = msi_session(a[0]);
    if (!s)
        return 6;
    if (!a[1] || !a[2])
        return 87;
    if (s->cost_step != CostDone)
        return 267;
    if (s->choices.frozen || msi_get(s, MSI_LITERAL("Installed")).n)
        return 50;
    int wide = id == ApiMsiSetTargetPathW;
    unsigned n;
    u32 status = msi_read_text(a[1], wide, &n);
    if (status)
        return status;
    if (!n || n > MsiPropertyName)
        return 87;
    unsigned row = 0;
    while (row < s->cost_folders && !msi_same(msi_books[s->index].strings[s->cost_paths[row].key],
                                              (MsiText){msi.scratch, n}))
        row++;
    if (row == s->cost_folders)
        return msi_missing(267, 2727, (MsiText){msi.scratch, n});
    status = msi_read_text(a[2], wide, &n);
    if (status)
        return status;
    // Never interpret a relative path against the caller's working directory.
    if (n < 3 || msi.scratch[1] != ':' || msi.scratch[2] != '\\' || msi.scratch[n - 1] != '\\')
        return 267;
    ResolvedPath path;
    if (!resolve_counted((const u8 *)msi.scratch, 2 * n, 0, &path))
        return 267;
    u16 dest[PathUnits];
    unsigned head = full_path(&path.relative, 1, (u8 *)dest);
    const MsiDirectoryCost *old = &s->cost_paths[row];
    MsiDirectoryCost next[FileCount];
    unsigned changed = 0;
    for (unsigned i = 0; i < s->cost_folders; i++) {
        const MsiDirectoryCost *dir = s->cost_paths + i;
        if (!msi_target_below(old, dir))
            continue;
        unsigned tail = dir->target_units - old->target_units;
        if (tail >= PathUnits - head)
            return 206;
        MsiDirectoryCost *copy = next + i;
        *copy = *dir;
        memcpy(copy->target, dest, 2 * head);
        memcpy(copy->target + head, dir->target + old->target_units, 2 * tail);
        copy->target_units = head + tail;
        if (!resolve_counted((const u8 *)copy->target, 2 * copy->target_units, 0, &path))
            return 267;
        status = msi_target_status(path.relative);
        if (status)
            return status;
        changed |= 1u << i;
    }
    if (!(changed & (1u << row)))
        return MsiInvalid;
    // MsiGetProperty, MsiFormatRecord and MsiGetTargetPath read the same
    // snapshot. All possible failures precede the first change to it.
    for (unsigned i = 0; i < s->cost_folders; ++i)
        if (changed & (1u << i))
            s->cost_paths[i] = next[i];
    s->changed_targets |= changed;
    return 0;
}
// An immediate action may edit targets between CostFinalize and
// InstallValidate. Rebind the affected folders before the plan freezes.
// The normal file plan will still compare every row against the session.
static u32 msi_bind_targets(MsiPlan *p) {
    MsiSession *s = p->session;
    if (!s->changed_targets)
        return 0;
    if (!p->costed || p->dirs->rows != s->cost_folders)
        return MsiInvalid;
    for (unsigned i = 0; i < s->cost_folders; ++i) {
        if (!(s->changed_targets & (1u << i)))
            continue;
        const MsiDirectoryCost *dir = &s->cost_paths[i];
        ResolvedPath path;
        if (dir->key != msi_raw(p->dirs, i, 0) || !p->folders[i].resolved ||
            !resolve_counted((const u8 *)dir->target, 2 * dir->target_units, 0, &path))
            return MsiInvalid;
        p->folders[i].target = path.relative;
    }
    return 0;
}

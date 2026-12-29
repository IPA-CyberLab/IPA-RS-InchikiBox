// One canonical directory, no separator injection or variable expansion.
static int valid_path_folder(const Name *folder) {
    unsigned n = units(folder);
    Name check;
    if (!n || n >= NameUnits || !disk_name(&check, (const u8 *)folder->ch, 2 * n, 0))
        return 0;
    for (unsigned i = 0; i < n; ++i)
        if (folder->ch[i] == ';' || folder->ch[i] == '%' || folder->ch[i] == '"')
            return 0;
    return 1;
}
static unsigned encode_machine_path(u8 *dest, const Name *folder) {
    unsigned n = sizeof env_path_start - 2, bytes = units(folder) * 2;
    _Static_assert(sizeof env_path_start + 2 * NameUnits + 2 <= ValueBytes, "machine path size");
    memcpy(dest, env_path_start, n);
    memcpy(dest + n, folder->ch, bytes);
    encode(dest + n + bytes, 2, '\\');
    encode(dest + n + bytes + 2, 2, 0);
    return n + bytes + 4;
}
static int decode_machine_path(const RegistryValue *v, Name *out) {
    unsigned start = sizeof env_path_start - 2;
    if (!v || v->type != 2 || !same_name(&v->name, &env_path_name) || v->size > ValueBytes ||
        v->size <= start + 4 || decode(v->data + v->size - 4, 2) != '\\' ||
        decode(v->data + v->size - 2, 2))
        return 0;
    for (unsigned i = 0; i < start / 2; ++i)
        if (decode(v->data + 2 * i, 2) != env_path_start[i])
            return 0;
    return disk_name(out, v->data + start, v->size - start - 4, 0) && valid_path_folder(out);
}

// A private snapshot of the guest process environment. Win32 can change
// its own block independently. Never copy the Linux parent environment.
static u8 crt_env_first[EnvBytes], crt_env_now[EnvBytes];
static unsigned crt_first_size, crt_now_size, crt_env_changed;
static u64 crt_initial[2], crt_current[2];
static u64 crt_env_vector(const u8 *block, unsigned bytes, int wide) {
    unsigned entries = 0;
    for (unsigned i = 0; i + 2 < bytes; i += 2)
        if (!decode(block + i, 2))
            entries++;
    return startup_vector(block, bytes - 2, bytes == 4 ? 0 : entries, wide);
}
static unsigned crt_env_init(int wide) {
    if (crt_current[wide])
        return 0;
    if (!crt_first_size) {
        if (!valid_environment(var_page, var_size))
            return startup_error(22);
        crt_first_size = crt_now_size = var_size;
        memcpy(crt_env_first, var_page, var_size);
        memcpy(crt_env_now, var_page, var_size);
    }
    u64 slot = startup_address(StartupEnvironment + wide * 8);
    u64 initial = crt_env_vector(crt_env_first, crt_first_size, wide);
    if (!initial)
        return startup_error(12);
    u64 current = initial;
    if (crt_env_changed) {
        current = crt_env_vector(crt_env_now, crt_now_size, wide);
        if (!current) {
            release_crt_storage(initial);
            return startup_error(12);
        }
    }
    crt_initial[wide] = initial;
    crt_current[wide] = current;
    save(slot, 8, current);
    return 0;
}
// Reserve every replacement before publishing. Running out of guest
// memory cannot commit half of a narrow/wide/Win32 update.
static unsigned crt_env_store(const u8 *key, unsigned length, const u8 *value, unsigned size) {
    if (!valid_variable_key(key, length))
        return startup_error(22);
    u8 process[EnvBytes], next[EnvBytes];
    unsigned process_n = env_replace(process, var_page, var_size, key, length, value, size);
    unsigned next_n = env_replace(next, crt_env_now, crt_now_size, key, length, value, size);
    if (!next_n || !process_n)
        return startup_error(12);
    u64 table[2] = {0};
    for (unsigned w = 0; w < 2; w++) {
        if (!crt_current[w])
            continue;
        table[w] = crt_env_vector(next, next_n, w);
        if (!table[w]) {
            if (table[0])
                release_crt_storage(table[0]);
            return startup_error(12);
        }
    }
    for (unsigned w = 0; w < 2; w++) {
        if (!table[w])
            continue;
        if (crt_initial[w] != crt_current[w])
            release_crt_storage(crt_current[w]);
        crt_current[w] = table[w];
        save(startup_address(StartupEnvironment + w * 8), 8, table[w]);
    }
    apply_environment(process, process_n);
    memcpy(crt_env_now, next, next_n);
    crt_now_size = next_n;
    crt_env_changed = 1;
    return 0;
}
static unsigned crt_env_set(u64 name, u64 text, int wide, int pair) {
    u8 key[EnvBytes], value[EnvBytes];
    unsigned n, count;
    if (!guest_text(&name, wide, key, sizeof key, &n))
        return startup_error(22);
    if (pair) {
        if (!guest_text(&text, wide, value, sizeof value, &count))
            return startup_error(22);
        return crt_env_store(key, n, count ? value : 0, count);
    }
    for (unsigned i = 0; i < n; i += 2) {
        if (decode(key + i, 2) != '=')
            continue;
        count = n - i - 2;
        return crt_env_store(key, i, count ? key + i + 2 : 0, count);
    }
    return startup_error(22);
}
static u64 crt_env_read(unsigned id, int wide, const u64 *a) {
    int copy = id == Apigetenv_s || id == Api_wgetenv_s;
    int dup = id == Api_dupenv_s || id == Api_wdupenv_s;
    u64 name = a[copy ? 3 : dup ? 2 : 0];
    unsigned width = wide ? 2 : 1;
    if (copy) {
        if (!a[0] || (!a[1] != !a[2]))
            return startup_error(22);
        save(a[0], 8, 0);
        if (a[1])
            save(a[1], width, 0);
    }
    if (dup) {
        if (!a[0])
            return startup_error(22);
        save(a[0], 8, 0);
        if (a[1])
            save(a[1], 8, 0);
    }
    u8 key[EnvBytes];
    unsigned n;
    if (!guest_text(&name, wide, key, sizeof key, &n)) {
        universal_error(22);
        return copy || dup ? 22 : 0;
    }
    Variable hit;
    if (!env_locate(crt_env_now, crt_now_size, key, n, &hit))
        return 0;
    unsigned pos = hit.separator + 2, bytes = hit.next - pos;
    unsigned total = wide ? bytes : ansi_bytes(crt_env_now + pos, bytes, 0);
    if (!copy && !dup) {
        unsigned header = 8; // include the null pointer terminating the vector
        for (unsigned i = 0; i + 2 < crt_now_size; i += 2)
            if (!decode(crt_env_now + i, 2))
                header += 8;
        return crt_current[wide] + header + (wide ? pos : ansi_bytes(crt_env_now, pos, 0));
    }
    unsigned count = total / width;
    u64 dest;
    if (copy) {
        save(a[0], 8, count);
        if (!a[1])
            return 0;
        if (a[2] < count)
            return startup_error(34);
        dest = a[1];
    } else {
        dest = universal_new(total);
        if (!dest)
            return 12;
        save(a[0], 8, dest);
        if (a[1])
            save(a[1], 8, count);
    }
    u8 *out = access_at(dest, total, W);
    if (wide)
        memcpy(out, crt_env_now + pos, total);
    else
        ansi_bytes(crt_env_now + pos, bytes, out);
    return 0;
}
static u64 crt_environment_api(unsigned id, const u64 *a) {
    int wide = id == Api__p__wenviron || id == Api_initialize_wide_environment ||
               id == Api_get_initial_wide_environment || id == Api_wgetenv || id == Api_wgetenv_s ||
               id == Api_wdupenv_s || id == Api_wputenv || id == Api_wputenv_s;
    unsigned status = crt_env_init(wide);
    switch (id) {
    case Api__p__environ:
    case Api__p__wenviron:
        return status ? 0 : startup_address(StartupEnvironment + wide * 8);
    case Api_initialize_narrow_environment:
    case Api_initialize_wide_environment:
        return status ? ~0u : 0;
    case Api_get_initial_narrow_environment:
    case Api_get_initial_wide_environment:
        return status ? 0 : crt_initial[wide];
    case Api_putenv:
    case Api_wputenv:
        return status || crt_env_set(a[0], 0, wide, 0) ? ~0u : 0;
    case Api_putenv_s:
    case Api_wputenv_s:
        return status ? status : crt_env_set(a[0], a[1], wide, 1);
    case Apigetenv:
    case Api_wgetenv:
        return status ? 0 : crt_env_read(id, wide, a);
    case Apigetenv_s:
    case Api_wgetenv_s:
    case Api_dupenv_s:
    case Api_wdupenv_s:
        return status ? status : crt_env_read(id, wide, a);
    default:
        fail("unsupported UCRT startup", id);
    }
}

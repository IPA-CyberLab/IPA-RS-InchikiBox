typedef struct {
    u8 *data;
    u64 used;
} Blob;
static Blob program, dependency;
static u8 *file;
static u64 length;
static u64 field(u64 pos, unsigned bytes) {
    if (pos > length || bytes > length - pos)
        fail("truncated PE", pos);
    return decode(file + pos, bytes);
}
static u64 dir[16], size[16];
static u64 rva(u64 offset, unsigned bytes) {
    if (offset >= Capacity)
        fail("invalid RVA", offset);
    return load(current->va + offset, bytes);
}
static int matches(u64 at, const char *s, int fold) {
    for (;; at++, s++) {
        int c = rva(at, 1);
        if (fold && c >= 'A' && c <= 'Z')
            c += 32;
        if (c != *s)
            return 0;
        if (!c)
            return 1;
    }
}
static u8 imports[ApiCount];
static int owner_of(u64 name) {
    if (matches(name, "api-ms-win-core-synch-l1-2-0.dll", 1))
        return Synch2;
    if (matches(name, "ntoskrnl.exe", 1))
        return NtKernel;
    if (matches(name, "ntdll.dll", 1))
        return Ntdll;
    if (matches(name, "kernel32.dll", 1))
        return Kernel32;
    if (matches(name, "user32.dll", 1))
        return User32;
    if (matches(name, "gdi32.dll", 1))
        return Gdi32;
    if (matches(name, "imm32.dll", 1))
        return Imm32;
    if (matches(name, "advapi32.dll", 1))
        return Advapi32;
    return Custom;
}
static char dll_name[128], symbols[64][128];
static u64 functions[64], dll_entry, dll_tls, dll_tls_bytes;
static unsigned exports, ordinals[64], dll_imported;
static void symbol(char *out, u64 offset, int fold) {
    for (unsigned i = 0; i < 128; i++) {
        int c = rva(offset + i, 1);
        if (fold && c >= 'A' && c <= 'Z')
            c += 32;
        out[i] = c;
        if (!c && i)
            return;
        if (c < 33 || c > 126)
            fail("invalid export name", offset);
    }
    fail("long export name", offset);
}
static void read_exports(void) {
    u64 d = dir[0];
    if (size[0] < 40)
        fail("missing export directory", d);
    symbol(dll_name, rva(d + 12, 4), 1);
    u64 base = rva(d + 16, 4), count = rva(d + 20, 4), table = rva(d + 28, 4);
    exports = rva(d + 24, 4);
    if (!exports || exports > 64 || count != exports || owner_of(rva(d + 12, 4)))
        fail("unsupported DLL exports", exports);
    for (unsigned i = 0; i < exports; i++) {
        u64 ordinal = rva(rva(d + 36, 4) + 2 * i, 2);
        if (ordinal >= count || !base || base + ordinal > 65535)
            fail("invalid export ordinal", ordinal);
        ordinals[i] = base + ordinal;
        for (unsigned j = 0; j < i; j++)
            if (ordinals[i] == ordinals[j])
                fail("duplicate export ordinal", ordinal);
        symbol(symbols[i], rva(rva(d + 32, 4) + 4 * i, 4), 0);
        u64 offset = rva(table + 4 * ordinal, 4);
        if (offset >= Capacity || (offset >= d && offset < d + size[0]))
            fail("invalid or forwarded export", offset);
        functions[i] = library.va + offset;
        access_at(functions[i], 1, X);
    }
}
static u64 resolve(unsigned module, u64 name) {
    if (module) {
        for (unsigned i = 0; i < ApiCount; i++)
            if (module == services[i].module && matches(name, services[i].name, 0)) {
                imports[i] = 1;
                return GATE + i * GateStride;
            }
    } else {
        for (unsigned i = 0; i < exports; i++)
            if (matches(name, symbols[i], 0))
                return functions[i];
    }
    char s[128];
    symbol(s, name, 0);
    say("unsupported import ");
    say(s);
    say(" ");
    fail("name RVA", name);
}
static u64 by_ordinal(u64 ordinal) {
    for (unsigned i = 0; i < exports; i++)
        if (ordinals[i] == ordinal)
            return functions[i];
    return 0;
}
static void bind_imports(void) {
    if (!size[1] && !size[12])
        return;
    u64 d = dir[1], iat = dir[12], end = iat + size[12];
    if ((size[1] < 40 || size[1] > 320 || size[1] % 20) || size[12] < 16 || size[12] > 4096 ||
        size[12] % 8 || iat % 8)
        fail("import directory", d);
    u64 targets[512];
    unsigned used = 0;
    for (; d < dir[1] + size[1] - 20; d += 20) {
        u64 lookup = rva(d, 4), dll = rva(d + 12, 4);
        if (!lookup || rva(d + 4, 8) || rva(d + 16, 4) != iat + used * 8)
            fail("invalid import descriptor", d);
        int module = owner_of(dll);
        if (driver_worker != (module == NtKernel))
            fail("user/kernel import mismatch", dll);
        if (!module && (!exports || !matches(dll, dll_name, 1)))
            fail("unsupported DLL", dll);
        if (!module)
            dll_imported = 1;
        for (unsigned i = 0;; i += 8) {
            u64 slot = iat + 8 * used, name = rva(lookup + i, 8);
            if (slot >= end || name != rva(slot, 8))
                fail("invalid thunk", slot);
            if (!name) {
                if (!i)
                    fail("empty import descriptor", d);
                targets[used++] = 0;
                break;
            }
            if (!module && (name >> 63)) {
                u64 target = by_ordinal(name & ~(1ul << 63));
                if (!target)
                    fail("unresolved DLL ordinal", name);
                targets[used++] = target;
                continue;
            }
            if (name >= Capacity - 2)
                fail("ordinal or invalid import", name);
            targets[used++] = resolve(module, name + 2);
        }
    }
    for (unsigned i = 0; i < 20; i += 4)
        if (rva(d + i, 4))
            fail("import terminator", d + i);
    if (used * 8 != size[12])
        fail("IAT size", size[12]);
    for (unsigned i = 0; i < used; i++)
        encode(current->bytes + iat + 8 * i, 8, targets[i]);
}
static void relocations(u64 delta) {
    // Map only ordered DIR64 entries and ABSOLUTE padding. Do not patch relocation metadata.
    u64 last = Page;
    u64 end = dir[5] + size[5];
    for (u64 d = dir[5]; d < end;) {
        if (end - d < 8)
            fail("short relocation", d);
        u64 page = rva(d, 4), n = rva(d + 4, 4);
        if (page % Page || n < 8 || n % 4 || n > end - d)
            fail("relocation block", d);
        for (unsigned i = 8; i < n; i += 2) {
            u64 item = rva(d + i, 2);
            if (!(item >> 12))
                continue;
            if (item >> 12 != 10)
                fail("unsupported relocation", item);
            u64 offset = page + (item & 4095);
            if (offset < last || (offset < end && offset + 8 > dir[5]))
                fail("overlapping relocation", offset);
            last = offset + 8;
            u64 original = rva(offset, 8);
            if (delta)
                encode(current->bytes + offset, 8, original + delta);
        }
        d += n;
    }
}
static void load_pe(Blob *blob, int dll) {
    current = dll ? &library : &exe;
    file = blob->data;
    length = blob->used;
    u64 h = field(60, 4), o = h + 24;
    if (field(0, 2) != 0x5a4d || h < 64 || field(h, 4) != 0x4550)
        fail("PE signature", h);
    unsigned machine = field(h + 4, 2), count = field(h + 6, 2);
    if (!dll && library.va && arm != (machine == 0xaa64))
        fail("DLL Machine mismatch", machine);
    arm = machine == 0xaa64;
    if (machine == 0xa641 || machine == 0xa64e)
        fail(machine == 0xa641 ? "unsupported ARM64EC" : "unsupported ARM64X", machine);
    if (!arm && machine != 0x8664)
        fail("unsupported Machine", machine);
    unsigned subsystem = field(o + 68, 2);
    if (driver_worker && (dll || subsystem != 1))
        fail("expected native driver PE", subsystem);
    if ((field(h + 22, 2) & 0x2002) != (dll ? 0x2002 : 2) || !count || count > 96 ||
        field(h + 20, 2) != 240 || field(o, 2) != 0x20b ||
        (!driver_worker && !dll && subsystem != 3 && subsystem != 2) || field(o + 108, 4) != 16)
        fail("expected PE32+ executable", o);
    current->va = field(o + 24, 8);
    u64 preferred = current->va;
    if (!preferred || preferred % 65536 || preferred > STACK - Capacity)
        fail("image base", preferred);
    if (field(o + 112 + 5 * 8, 4) && (field(o + 70, 2) & 64)) {
        if (field(h + 22, 2) & 1)
            fail("relocations stripped", preferred);
        current->va =
            preferred + Capacity <= STACK - Capacity ? preferred + Capacity : preferred - Capacity;
    }
    if (!dll && library.va && current->va < library.va + Capacity &&
        library.va < current->va + Capacity)
        fail("module overlap", current->va);
    u64 headers = field(o + 60, 4), extent = field(o + 56, 4), section = o + 240;
    if (!current->va || current->va % 65536 || current->va > STACK - Capacity ||
        extent > Capacity || field(o + 32, 4) != Page || field(o + 36, 4) != 512 || headers % 512 ||
        headers > length || headers > extent || headers < section + 40 * count)
        fail("image layout", current->va);
    for (unsigned i = 0; i < headers; i++)
        current->bytes[i] = file[i];
    u64 next = (headers + 4095) & ~4095ul, raw_end = headers;
    for (unsigned i = 0; i < next / Page; i++)
        current->modes[i] = R;
    for (unsigned i = 0; i < count; i++, section += 40) {
        u64 va = field(section + 12, 4), mem = field(section + 8, 4);
        u64 raw = field(section + 20, 4), n = field(section + 16, 4),
            flags = field(section + 36, 4);
        if (n > mem)
            mem = n;
        if (!mem || va != next || va + mem > extent || n % 512 ||
            (n && (raw % 512 || raw < raw_end || raw + n > length)))
            fail("section bounds", va);
        unsigned mode = R | ((flags >> 30) & 2) | ((flags >> 27) & 4);
        if (!(flags & 0x40000000) || mode == 7)
            fail("section protection", flags);
        next = (va + mem + 4095) & ~4095ul;
        for (u64 j = va / Page; j < next / Page; j++)
            current->modes[j] = mode;
        for (u64 j = 0; j < n; j++)
            current->bytes[va + j] = file[raw + j];
        if (n)
            raw_end = raw + n;
    }
    if (next != extent)
        fail("SizeOfImage", extent);
    for (unsigned i = 0; i < 16; i++) {
        dir[i] = field(o + 112 + 8 * i, 4);
        size[i] = field(o + 116 + 8 * i, 4);
        if (!dir[i] && !size[i])
            continue;
        if (i != 1 && i != 3 && i != 5 && (i != 9 || driver_worker) && i != 12 && (!dll || i != 0))
            fail("unsupported directory", i);
        if (dir[i] < headers || !size[i] || dir[i] + size[i] > extent)
            fail("directory bounds", i);
        access_at(current->va + dir[i], size[i], R);
    }
    relocations(current->va - preferred);
    bind_imports();
    prepare_functions(current, dir[3], size[3]);
    if (dll) {
        u64 address = field(o + 16, 4);
        if (address) {
            if (address >= extent || (arm && address % 4))
                fail("DLL entry outside image or unaligned", address);
            dll_entry = library.va + address;
            access_at(dll_entry, arm ? 4 : 1, X);
        }
        dll_tls = dir[9];
        dll_tls_bytes = size[9];
        read_exports();
        return;
    }
    if (library.va && !dll_imported)
        fail("supplied DLL is not a dependency", library.va);
    if (field(o + 16, 4) >= extent)
        fail("entry outside image", field(o + 16, 4));
    pc = current->va + field(o + 16, 4);
    access_at(pc, 1, X);
    reg[arm ? 31 : 4] = STACK + StackSize - (arm ? 0 : 40);
}

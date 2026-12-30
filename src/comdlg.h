// Common dialogs run in the guest's UI thread. Only values interpreted
// according to the Win64 layout cross the modal loop, never a host pointer
// obtained from an OPENFILENAME or from a control's item data.
enum {
    DlgSizeError = 1,
    DlgInitError = 2,
    DlgNoHook = 11,
    DlgInvalidName = 0x3002,
    DlgBufferSmall = 0x3003,
    FileOverwrite = 2,
    FileHideReadOnly = 4,
    FileKeepDir = 8,
    FileExtensionChanged = 0x400,
    FileNeedPath = 0x800,
    FileNeedFile = 0x1000,
    FileNoReadOnly = 0x8000,
    FileNoCreateTest = 0x10000,
    FileNoNetwork = 0x20000,
    FileExplorer = 0x80000,
    FileNoLinks = 0x100000,
    FileNoRecent = 0x2000000,
    PickerEdit = 0x480,
    PickerList = 0x460,
    PickerFilter = 0x470,
    PickerLocation = 0x440,
    PickerStatus = 0x441,
    PickerMaxFilters = 8
};
static u32 picker_error(u32 reason, u32 code) {
    threads[running].dialog_error = reason;
    return error(code);
}
static u32 file_title(int wide, const u64 *a) {
    u64 source = a[0];
    u8 path[520];
    unsigned n;
    if (!guest_text(&source, wide, path, sizeof path, &n))
        return 0xffffffffu;
    // The observed display name uses the last non-empty backslash
    // component. It is not a path to open. Slashes, colons and wildcard
    // characters survive here. Filesystem validation remains separate.
    while (n && decode(path + n - 2, 2) == '\\')
        n -= 2;
    if (!n)
        return (u32)-10;
    unsigned leaf = n;
    while (leaf && decode(path + leaf - 2, 2) != '\\')
        leaf -= 2;
    unsigned cap = (u16)a[2],
             size = (wide ? (n - leaf) / 2 : ansi_bytes(path + leaf, n - leaf, 0)) + 1;
    if (cap < size)
        return size;
    if (!a[1])
        return 0xffffffffu;
    text_result(path + leaf, n - leaf, wide, a[1], cap, 0);
    return 0;
}
typedef struct {
    u64 arg, file, title;
    u32 capacity, title_capacity, flags;
    int wide, save;
    Name caption, folder, initial, extension;
    Name labels[PickerMaxFilters], masks[PickerMaxFilters];
    unsigned count, index;
    int confirming;
    Name confirmed_path;
} FilePicker;
static FilePicker picker;
static int picker_read(u64 *address, Name *text) {
    unsigned n;
    if (!guest_text(address, picker.wide, (u8 *)text->ch, sizeof text->ch - 2, &n))
        return 0;
    text->ch[n / 2] = 0;
    return 1;
}
static int picker_filters(u64 address, unsigned index) {
    if (address) {
        while (load(address, picker.wide ? 2 : 1)) {
            if (picker.count == PickerMaxFilters)
                return 0;
            Name *label = picker.labels + picker.count, *mask = picker.masks + picker.count;
            if (!picker_read(&address, label) || !picker_read(&address, mask) || !mask->ch[0])
                return 0;
            for (unsigned i = 0; mask->ch[i]; i++)
                if (mask->ch[i] == '/' || mask->ch[i] == '\\' || mask->ch[i] == ':')
                    return 0;
            picker.count++;
        }
    }
    if (!picker.count) {
        picker.labels[0] = (Name){u"すべてのファイル (*.*)"};
        picker.masks[0] = (Name){u"*.*"};
        picker.count = 1;
    }
    picker.index = index && index <= picker.count ? index - 1 : 0;
    return 1;
}
// The initial file buffer has an explicit capacity, in bytes for A and
// UTF-16 code units for W. Do not probe for its terminator past that limit.
static int picker_initial(void) {
    u32 unit = picker.wide ? 2 : 1;
    unsigned n = 0;
    while (n < picker.capacity && n < 260 && load(picker.file + n * unit, unit))
        n++;
    if (n == picker.capacity || n == 260)
        return 0;
    if (!n)
        return 1;
    u64 address = picker.file;
    u8 text[520];
    unsigned bytes;
    if (!guest_text(&address, picker.wide, text, sizeof text, &bytes))
        return 0;
    ResolvedPath path;
    if (!resolve_from(text, bytes, 0, &picker.folder, &path) || path.trailing ||
        !path.relative.ch[0])
        return 0;
    picker.folder = parent_name(&path.relative);
    unsigned start = leaf_index(&path.relative);
    memcpy(picker.initial.ch, path.relative.ch + start, 2 * (units(&path.relative) - start + 1));
    return 1;
}
static int picker_args(unsigned id, u64 arg) {
    threads[running].dialog_error = 0;
    if (!arg)
        return picker_error(DlgInitError, 87);
    unsigned size = load(arg, 4);
    if (size != 152 && size != 136)
        return picker_error(DlgSizeError, 87);
    if (window.hwnd || active_destruction || load(arg + 8, 8))
        return picker_error(DlgInitError, 50);
    io_buffer(arg, size, R | W);
    picker = (FilePicker){.arg = arg,
                          .file = load(arg + 48, 8),
                          .capacity = load(arg + 56, 4),
                          .title = load(arg + 64, 8),
                          .title_capacity = load(arg + 72, 4),
                          .flags = load(arg + 96, 4),
                          .wide = id == ApiGetOpenFileNameW || id == ApiGetSaveFileNameW,
                          .save = id == ApiGetSaveFileNameW || id == ApiGetSaveFileNameA,
                          .folder = process_directory};
    if (!picker.file || !picker.capacity)
        return picker_error(DlgInvalidName, 87);
    if ((picker.flags & 0x20) && !load(arg + 120, 8))
        return picker_error(DlgNoHook, 87);
    const u32 available = FileOverwrite | FileHideReadOnly | FileKeepDir | FileExtensionChanged |
                          FileNeedPath | FileNeedFile | FileNoReadOnly | FileNoCreateTest |
                          FileNoNetwork | FileExplorer | FileNoLinks | FileNoRecent;
    if ((picker.flags & ~available) || load(arg + 32, 8) || (size == 152 && load(arg + 148, 4)))
        return picker_error(DlgInitError, 50);
    u64 caption = load(arg + 88, 8), ext = load(arg + 104, 8), dir = load(arg + 80, 8);
    if (caption && !picker_read(&caption, &picker.caption))
        return picker_error(DlgInitError, 87);
    if (ext && !picker_read(&ext, &picker.extension))
        return picker_error(DlgInvalidName, 87);
    if (picker.extension.ch[0] && !disk_component(picker.extension.ch, units(&picker.extension), 0))
        return picker_error(DlgInvalidName, 123);
    if (!picker_filters(load(arg + 24, 8), load(arg + 44, 4)))
        return picker_error(DlgInitError, 87);
    if (dir && load(dir, picker.wide ? 2 : 1)) {
        ResolvedPath path;
        if (!resolve_path(dir, picker.wide, 0, &path))
            return picker_error(DlgInvalidName, last_error);
        picker.folder = path.relative;
    }
    if (!picker_initial())
        return picker_error(DlgInvalidName, 123);
    if (!font_data)
        return picker_error(DlgInitError, NoResourceData);
    return 1;
}
static unsigned picker_count(const u16 *text, unsigned n) {
    return picker.wide ? n : ansi_bytes((const u8 *)text, 2 * n, 0);
}
static int picker_choose(const Name *path) {
    // Commit only after verifying all outputs, including an optional
    // file title and the ANSI byte offsets of both returned components.
    u16 text[PathUnits];
    unsigned n = full_path(path, 0, (u8 *)text);
    unsigned first = RootLength + 1 + leaf_index(path), ext = 0;
    if (first >= n || n >= PathUnits)
        return picker_error(DlgInvalidName, 123);
    text[n] = 0;
    for (unsigned i = first; i < n; i++)
        if (text[i] == '.')
            ext = i + 1;
    unsigned len = picker_count(text, n), unit = picker.wide ? 2 : 1;
    if (len >= picker.capacity) {
        if (picker.capacity >= 2 / unit)
            save(picker.file, 2, len + 1);
        return picker_error(DlgBufferSmall, 122);
    }
    u32 title_units = n - first;
    unsigned title_bytes = 0;
    if (picker.title && picker.title_capacity) {
        while (title_units && picker_count(text + first, title_units) >= picker.title_capacity) {
            title_units--;
            if (title_units && edit_lead(text[first + title_units - 1]))
                title_units--;
        }
        title_bytes = picker_count(text + first, title_units);
        io_buffer(picker.title, (title_bytes + 1) * unit, W);
    }
    io_buffer(picker.arg + 44, 4, W);
    io_buffer(picker.arg + 96, 8, W);
    io_buffer(picker.file, (len + 1) * unit, W);
    u32 flags = picker.flags & ~FileExtensionChanged;
    if (picker.extension.ch[0]) {
        unsigned size = units(&picker.extension);
        if (!ext || n - ext != size)
            flags |= FileExtensionChanged;
        else
            for (unsigned i = 0; i < size; i++)
                if (disk_fold(text[ext + i]) != disk_fold(picker.extension.ch[i]))
                    flags |= FileExtensionChanged;
    }
    Name dir = parent_name(path);
    if (!(picker.flags & FileKeepDir) && !same_disk_name(&dir, &process_directory)) {
        Message m = {.op = ChangeFolder};
        put_path(&m, &dir);
        if (!rpc(&m))
            return picker_error(DlgInvalidName, last_error);
        process_directory = dir;
    }
    text_result((u8 *)text, n * 2, picker.wide, picker.file, picker.capacity, 0);
    if (picker.title && picker.title_capacity)
        text_result((u8 *)(text + first), title_units * 2, picker.wide, picker.title,
                    picker.title_capacity, 0);
    save(picker.arg + 44, 4, picker.index + 1);
    save(picker.arg + 96, 4, flags);
    save(picker.arg + 100, 2, picker_count(text, first));
    save(picker.arg + 102, 2, ext ? picker_count(text, ext) : 0);
    threads[running].dialog_error = 0;
    return 1;
}
#include "filepicker.h"

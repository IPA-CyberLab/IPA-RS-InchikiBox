// Look up data in the importing process's PE images only.
enum { MenuResource = 4, AccelResource = 9, IndirectMenuBytes = 256 * 1024 };
typedef struct {
    const u8 *data;
    u64 address;
    u32 size;
} UiResource;
static int ui_resource(u64 instance, u64 name, int wide, unsigned number, UiResource *out) {
    int index = instance ? by_module_address(instance, 1) : 0;
    if (index < 0)
        return error(6);
    Module *m = module_image(index);
    if (!m->size[2])
        return error(NoResourceData);
    ResourceKey kind = {.number = number}, key;
    if (!resource_key(name, wide, &key))
        return error(87);
    const u8 *entry = resource_info(m, &kind, &key, 0);
    if (!entry)
        return 0;
    u32 start = decode(entry, 4);
    *out = (UiResource){image_table(m, start, decode(entry + 4, 4)), m->va + start,
                        decode(entry + 4, 4)};
    return 1;
}
#include "menutemplate.h"
static u64 load_menu_resource(u64 instance, u64 name, int wide) {
    UiResource r;
    if (!ui_resource(instance, name, wide, MenuResource, &r))
        return 0;
    return parse_menu((UiStream){.data = r.data, .length = r.size});
}
#include "accelerators.h"

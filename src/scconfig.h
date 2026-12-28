// The launcher supplies the image on every boot. A stored service is
// otherwise visible to read-only clients as stopped. Stored paths are
// never used for host I/O.
enum { ScStored = 128, ScQueryAccess = 1, ScQueryStatus = 4 };
static ScRecord live_config;
static void sc_restore(void) {
    if (!saved_service.name.ch[0])
        return;
    if (persistent_service) {
        if (boot_from_volume != !!saved_service.bound)
            fail("registered service requires matching storage mode", saved_service.bound);
        const Name *selected = boot_from_volume ? &approved[1].name : &service_image;
        if (!name_equal_folded(&saved_service.image, selected))
            fail("registered service image does not match launcher", 0);
        live_config = saved_service;
        scm.name = live_config.name;
        scm.installed = 1;
        scm.status[0] = ServiceOwn;
        scm.status[1] = ServiceStopped;
    } else if ((scm.installed && name_equal_folded(&saved_service.name, &scm.name)) ||
               group_index(&saved_service.name) != SharedServices)
        fail("reserved session service name", 0);
}
static int sc_readonly(const Name *name) {
    return !persistent_service && saved_service.name.ch[0] &&
           name_equal_folded(&saved_service.name, name);
}
static unsigned sc_create_config(Message *m, unsigned n, const Name *key) {
    unsigned d = m->view & 0xffff, start = m->view >> 16;
    // Old packets describe only a demand-start service with no separate display name.
    if (!m->view)
        start = 3;
    if ((start != 2 && start != 3) || (device_mode && m->view) || d > n - m->b)
        return 50;
    Name image = {0}, display = *key;
    unsigned bytes = n - m->b - d;
    if (!parse_units(&image, m->data + m->b, bytes, 1) || !same_name(&image, &service_image))
        return 2;
    if (d && !sc_display_name(&display, m->data + n - d, d))
        return 87;
    if (sc_readonly(key))
        return 1073;
    live_config =
        (ScRecord){.name = *key, .display = display, .image = image, .start = start, .error = 1};
    if (persistent_service) {
        saved_service = live_config;
        state_dirty = 1;
        state_save();
    }
    return 0;
}
// Encode the Win64 QUERY_SERVICE_CONFIGW with offsets. Only the worker
// translates these offsets to virtual pointers in its guest address space.
static unsigned sc_config_reply(const ScHandle *h, Message *m, unsigned n) {
    if (!(h->access & ScQueryAccess))
        return 5;
    if (n)
        return 87;
    const ScRecord *r;
    ScRecord fallback = {0};
    unsigned type = ServiceOwn;
    if (h->kind == ScStored)
        r = &saved_service;
    else if (h->kind == 2 && !device_mode) {
        if (live_config.name.ch[0])
            r = &live_config;
        else {
            fallback =
                (ScRecord){.image = service_image, .display = scm.name, .start = 3, .error = 1};
            r = &fallback;
        }
    } else if (h->kind >= GroupHandle && h->kind - GroupHandle < service_group.count) {
        fallback = (ScRecord){.image = service_image,
                              .display = service_group.entries[h->kind - GroupHandle].name,
                              .start = network_services ? 2 : 3,
                              .error = 1};
        r = &fallback;
        type = SharedProcess;
    } else
        return h->kind == 2 ? 50 : 6;
    static const u16 prefix[] = u"C:\\Inchiki\\", account[] = u"LocalSystem";
    unsigned a = units(&r->image), d = units(&r->display);
    if (!a || !d)
        return 13;
    unsigned user = 64 + sizeof(prefix) + 2 * a;
    unsigned label = user + sizeof(account);
    unsigned size = label + 2 * (d + 1);
    if (size > sizeof(m->data))
        return 13;
    if (m->a < size) {
        m->b = size;
        return 122;
    }
    memset(m->data, 0, size);
    encode(m->data, 4, type);
    encode(m->data + 4, 4, r->start);
    encode(m->data + 8, 4, r->error);
    encode(m->data + 16, 8, 64);
    encode(m->data + 48, 8, user);
    encode(m->data + 56, 8, label);
    memcpy(m->data + 64, prefix, sizeof(prefix) - 2);
    memcpy(m->data + 64 + sizeof(prefix) - 2, r->image.ch, 2 * a);
    memcpy(m->data + user, account, sizeof(account));
    memcpy(m->data + label, r->display.ch, d * 2);
    m->value = 1;
    m->n = size;
    return 0;
}
static unsigned sc_saved_status(const ScHandle *h, Message *m, unsigned n) {
    if (m->op != ScQuery || !(h->access & ScQueryStatus))
        return 5;
    if (n != 28 && n != 36)
        return 87;
    u32 stopped[7] = {ServiceOwn, ServiceStopped};
    if (start_installed && installing.installed &&
        name_equal_folded(&saved_service.name, &installing.name)) {
        sc_write_status(m, n, installing.status);
        if (n == 36 && installing.status[1] == ServiceRunning)
            encode(m->data + 28, 4, guest_pid(2));
    } else
        sc_write_status(m, n, stopped);
    m->value = 1;
    return 0;
}

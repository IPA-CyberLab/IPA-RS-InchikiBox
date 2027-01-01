// The launcher supplies the image on every boot. A stored service is
// otherwise visible to read-only clients as stopped. Stored paths are
// never used for host I/O.
enum {
    ScStored = 128,
    ScQueryAccess = 1,
    ScChangeAccess = 2,
    ScQueryStatus = 4,
    ScReadControl = 0x20000
};
static ScRecord live_config;
// A description is data only. It never selects a loader, executable,
// account, command, resource file, dependency or start policy.
enum {
    ServiceDescription = 1,
    ChangeDescription,
    KeepDescription,
    ReadDelay,
    ReadServiceSid,
    ReadFailureFlag,
    ReadProtection,
    ReadUnknown,
    ChangeSettings,
    ReadServiceDacl
};
static int sc_number_view(unsigned view) {
    return view >= ReadDelay && view <= ReadProtection;
}
static unsigned sc_change_access(const ScHandle *h) {
    if (!(h->access & ScChangeAccess) || h->owner || h->kind != 2 || !service_mode ||
        service_group.count || device_mode || boot_service || !scm.installed ||
        !live_config.name.ch[0])
        return 5;
    return scm.deleted ? 1072 : 0;
}
static int sc_label_taken(const Name *display) {
    return !persistent_service && saved_service.name.ch[0] &&
           (name_equal_folded(display, &saved_service.name) ||
            name_equal_folded(display, &saved_service.display));
}
static void sc_publish_config(void) {
    if (persistent_service) {
        saved_service = live_config;
        state_dirty = 1;
        state_save();
    }
}
static unsigned sc_change_settings(const ScHandle *h, Message *m, unsigned n) {
    unsigned err = sc_change_access(h);
    if (err)
        return err;
    // The wire has no image, group, dependency, credential or tag field.
    // Preserve the launcher's selection and the normal error policy.
    if ((m->b != ~0u && m->b != ServiceOwn) || (m->c != ~0u && m->c != 1))
        return 50;
    unsigned start = m->a == ~0u ? live_config.start : m->a;
    if (!sc_start_kind(start))
        return 87;
    if (live_config.bound && start != 2)
        return 50;
    Name label = live_config.display;
    if (n) {
        label = (Name){0};
        if (!sc_display_name(&label, m->data, n))
            return 87;
        if (label.ch[0] == '@')
            return 50;
        if (sc_label_taken(&label))
            return 1078;
    }
    // Publish both fields only after validating the entire request. A
    // running service continues until its handler actually reports a stop.
    if (start != live_config.start || !same_name(&label, &live_config.display)) {
        live_config.display = label;
        live_config.start = start;
        sc_publish_config();
    }
    m->value = 1;
    return 0;
}
// Emit only an explicitly provisioned DACL. Never return adjacent audit
// ACEs or claim the session's synthetic services have a default Windows SD.
enum { ScRelativeHeader = 20, ScMaxDescriptor = 8192 };
static unsigned sc_read_dacl(const ScHandle *h, Message *m, unsigned n) {
    if (n || m->b || m->c || m->a > ScMaxDescriptor)
        return 87;
    if (h->owner || !(h->access & ScReadControl) || (h->kind != ScStored && h->kind != 2))
        return 5;
    const ScProtection *p =
        h->kind == ScStored ? &saved_service.protection : &live_config.protection;
    if (!p->dacl)
        return 50;
    if (!sc_acl_valid(p->data, p->dacl, p->sacl))
        return 1338;
    unsigned bytes = ScRelativeHeader + p->dacl;
    if (m->a < bytes) {
        m->b = bytes;
        return 122;
    }
    memset(m->data, 0, ScRelativeHeader);
    m->data[0] = 1;
    encode(m->data + 2, 2, 0x8004); // SE_SELF_RELATIVE | SE_DACL_PRESENT
    encode(m->data + 16, 4, ScRelativeHeader);
    memcpy(m->data + ScRelativeHeader, p->data, p->dacl);
    m->n = bytes;
    m->value = 1;
    return 0;
}
static unsigned sc_extra(const ScHandle *h, Message *m, unsigned n) {
    if (m->view == ReadServiceDacl)
        return sc_read_dacl(h, m, n);
    if (m->view == ChangeSettings)
        return sc_change_settings(h, m, n);
    if (m->b || m->c)
        return 87;
    if (m->view == ChangeDescription || m->view == KeepDescription) {
        unsigned err = sc_change_access(h);
        if (err)
            return err;
        if (m->a || (m->view == KeepDescription && n))
            return 87;
        if (m->view == ChangeDescription) {
            Name desc = {0};
            if (n && !sc_display_name(&desc, m->data, n))
                return 87;
            if (!same_name(&desc, &live_config.description)) {
                live_config.description = desc;
                sc_publish_config();
            }
        }
        m->value = 1;
        return 0;
    }
    if (sc_number_view(m->view)) {
        if (!(h->access & ScQueryAccess))
            return 5;
        if (n)
            return 87;
        if (!network_services || h->kind - GroupHandle >= service_group.count)
            return 50;
        if (m->a < 4) {
            m->b = 4;
            return 122;
        }
        // These launch records are created by configure_group. They
        // start at the barrier with no per-service SID, failure actions
        // or protected launch. They cannot be reconfigured by a PE.
        // Never infer these attributes for a saved or deferred service.
        encode(m->data, 4, 0);
        m->n = 4;
        m->value = 1;
        return 0;
    }
    if (m->view != ServiceDescription || n)
        return 87;
    if (!(h->access & ScQueryAccess))
        return 5;
    const Name *text = 0;
    if (h->kind == ScStored)
        text = &saved_service.description;
    else if (h->kind == 2 && !device_mode)
        text = &live_config.description;
    else if (h->kind < GroupHandle || h->kind - GroupHandle >= service_group.count)
        return 6;
    unsigned words = text ? units(text) : 0;
    unsigned bytes = 8 + (words ? 2 * (words + 1) : 0);
    if (m->a < bytes) {
        m->b = bytes;
        return 122;
    }
    encode(m->data, 8, words ? 8 : 0);
    if (words)
        memcpy(m->data + 8, text->ch, bytes - 8);
    m->n = bytes;
    m->value = 1;
    return 0;
}
// Dependency names have already passed decode_dependencies. Keep the
// stored MULTI_SZ boundary even if a record is incomplete.
static unsigned sc_next_dependency(const ScRecord *r, unsigned *at, Name *out) {
    unsigned units = r->dependency_units, begin = *at;
    if (units > NameUnits || begin >= units || r->dependencies[units - 1])
        return 13;
    unsigned end = begin;
    while (end < units && r->dependencies[end])
        end++;
    if (end == begin || end + 1 >= units)
        return 13;
    memcpy(out->ch, r->dependencies + begin, (end - begin + 1) * 2);
    *at = end + 1;
    return 0;
}
// Dependencies must be running in this same broker instance. A saved
// configuration or a process with the same display name is insufficient.
static unsigned sc_requirements(const ScRecord *r) {
    if (!r->dependency_units)
        return 0;
    if (r->dependency_units > NameUnits)
        return 13;
    if (!network_services || service_group.count < 4)
        return 1075;
    unsigned i = 0;
    while (i + 1 < r->dependency_units) {
        Name next = {0};
        if (sc_next_dependency(r, &i, &next))
            return 13;
        unsigned slot = group_index(&next);
        if (slot >= 4)
            return 1075;
        const SharedService *service = service_group.entries + slot;
        if (!service->registered || service->status[1] != ServiceRunning)
            return 1068;
    }
    return 0;
}
static void sc_restore(void) {
    if ((boot_network || boot_from_volume) &&
        !same_name(&saved_service.command, &approved_service_args))
        fail("registered service arguments do not match launcher", 193);
    if (boot_network) {
        // A stored name cannot select another approved guest executable.
        if (!saved_service.bound || !saved_service.name.ch[0] || saved_service.start != 2 ||
            !approved[2].reference || !same_name(&approved[2].name, &saved_service.image))
            fail("network service registration does not match image", 193);
        if (service_pipe.ch[0] && !name_equal_folded(&saved_service.name, &service_pipe_owner))
            fail("service pipe owner does not match registration", 5);
        installing.name = saved_service.name;
    }
    if (!saved_service.name.ch[0])
        return;
    if (persistent_service) {
        if (boot_from_volume != !!saved_service.bound)
            fail("registered service requires matching storage mode", saved_service.bound);
        const Name *selected = boot_from_volume ? &approved[1].name : &service_image;
        if (!name_equal_folded(&saved_service.image, selected))
            fail("registered service image does not match launcher", 0);
        unsigned missing = sc_requirements(&saved_service);
        if (missing)
            fail("service dependency at boot", missing);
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
    if (!sc_start_kind(start) || (device_mode && m->view) || d > n - m->b)
        return 50;
    Name image = {0}, display = *key;
    unsigned bytes = n - m->b - d;
    if (!parse_units(&image, m->data + m->b, bytes, 1) || !same_name(&image, &service_image))
        return 2;
    if (d && !sc_display_name(&display, m->data + n - d, d))
        return 87;
    if (sc_readonly(key))
        return 1073;
    if (sc_label_taken(key) || sc_label_taken(&display))
        return 1078;
    live_config =
        (ScRecord){.name = *key, .display = display, .image = image, .start = start, .error = 1};
    sc_publish_config();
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
        Name *image = group_owner(h->kind - GroupHandle) == peer_slot() ? &network_image : &service_image;
        fallback = (ScRecord){.image = *image,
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
    unsigned command = units(&r->command);
    unsigned user = 64 + sizeof(prefix) + 2 * a + (command ? 2 * (command + 3) : 0);
    unsigned label = user + sizeof(account);
    unsigned deps = label + 2 * (d + 1);
    unsigned size = deps + r->dependency_units * 2;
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
    if (r->dependency_units) {
        encode(m->data + 40, 8, deps);
        memcpy(m->data + deps, r->dependencies, r->dependency_units * 2);
    }
    encode(m->data + 48, 8, user);
    encode(m->data + 56, 8, label);
    u8 *path = m->data + 64;
    if (command) {
        encode(path, 2, '"');
        path += 2;
    }
    memcpy(path, prefix, sizeof(prefix) - 2);
    path += sizeof(prefix) - 2;
    memcpy(path, r->image.ch, 2 * a);
    if (command) {
        path += 2 * a;
        encode(path, 2, '"');
        encode(path + 2, 2, ' ');
        memcpy(path + 4, r->command.ch, 2 * command);
    }
    memcpy(m->data + user, account, sizeof(account));
    memcpy(m->data + label, r->display.ch, d * 2);
    m->value = 1;
    m->n = size;
    return 0;
}
static int sc_saved_active(void) {
    return (start_installed || boot_network) && installing.installed &&
           name_equal_folded(&saved_service.name, &installing.name);
}
static unsigned sc_saved_status(const ScHandle *h, Message *m, unsigned n) {
    if (m->op != ScQuery || !(h->access & ScQueryStatus))
        return 5;
    if (n != 28 && n != 36)
        return 87;
    u32 stopped[7] = {ServiceOwn, ServiceStopped};
    if (sc_saved_active()) {
        sc_write_status(m, n, installing.status);
        if (n == 36 && installing.status[1] == ServiceRunning)
            encode(m->data + 28, 4, guest_pid(2));
    } else
        sc_write_status(m, n, stopped);
    m->value = 1;
    return 0;
}

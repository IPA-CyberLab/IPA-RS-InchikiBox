// Name lookup is scoped to this broker and a manager handle owned by
// the requesting process. No host SCM, registry or path is consulted.
static unsigned service_name_lookup(const ScHandle *manager, Message *m, unsigned n) {
    if (manager->kind != 1)
        return 6;
    if (!(manager->access & 1))
        return 5;
    if (m->a > 1 || m->b || m->c || m->view || !n || (n & 1) || n >= NameUnits * 2)
        return 87;
    Name input = {0};
    int reverse = m->a;
    if (reverse ? !sc_display_name(&input, m->data, n) : !parse_units(&input, m->data, n, 0))
        return 123;
    // A persisted record may be visible even when no service process is
    // active. A booted persistent service is represented by its live entry.
    for (unsigned i = 0; i < service_group.count + 2; i++) {
        const Name *name, *display;
        const ScProtection *policy = 0;
        if (!i) {
            if (persistent_service || !saved_service.name.ch[0])
                continue;
            name = &saved_service.name;
            display = &saved_service.display;
            policy = &saved_service.protection;
        } else if (i == 1) {
            if (service_group.count || !scm.installed)
                continue;
            name = &scm.name;
            display = live_config.display.ch[0] ? &live_config.display : name;
            policy = &live_config.protection;
        } else {
            name = display = &service_group.entries[i - 2].name;
        }
        if (!name_equal_folded(&input, reverse ? display : name))
            continue;
        if (policy && !sc_permits(policy, manager->owner, ScQueryStatus))
            return 5;
        if (i == 1 && scm.deleted)
            return 1072;
        const Name *answer = reverse ? name : display;
        unsigned bytes = 2 * units(answer);
        if (!bytes || bytes >= NameUnits * 2)
            return 13;
        memcpy(m->data, answer->ch, bytes);
        m->n = bytes;
        m->value = 1;
        return 0;
    }
    return 1060;
}

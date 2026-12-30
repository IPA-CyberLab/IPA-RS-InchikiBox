// Called with a clean, approved service batch. The manifest copy never
// leaves this test and every launch view expires before its backing store.
static void service_control_args(Message request) {
    ScManagerState old = installing;
    unsigned base = request.n, service = base - request.service_bytes;
    encode(request.data + service + 6, 2, ScStartArgs | 2);
    u8 *p = request.data + base;
    static const u16 test[] = u"日本\0two words";
    CHECK(sizeof(test) + 4 + base <= FileBytes);
    encode(p, 2, 2);
    encode(p + 2, 2, sizeof(test));
    memcpy(p + 4, test, sizeof(test));
    request.service_bytes += 4 + sizeof(test);
    request.n += 4 + sizeof(test);
    start_installed = 0;
    CHECK(deploy_volume(&request) == 13);
    start_installed = 1;
    CHECK(!deploy_volume(&request) && !installed_args.data);
    ScArgView local = {0};
    CHECK(!validate_start_volume(&request, 0, &local) && local.data == p + 4 && local.count == 2 &&
          local.bytes == sizeof(test));
    CHECK(!installed_args.data && !sc_launch.count && !saved_service.name.ch[0]);

    const unsigned sizes[] = {0, 1, sizeof(test) - 1, sizeof(test) + 2, ScArgBytes + 2};
    for (unsigned i = 0; i < sizeof(sizes) / sizeof(*sizes); i++) {
        encode(p + 2, 2, sizes[i]);
        CHECK(deploy_volume(&request) == 13);
    }
    encode(p + 2, 2, sizeof(test));
    for (unsigned i = 0; i <= ScArgCount + 1; i++) {
        if (i == 2)
            continue;
        encode(p, 2, i);
        CHECK(deploy_volume(&request) == 13);
    }
    encode(p, 2, 2);
    encode(p + 4 + sizeof(test) - 2, 2, '!');
    CHECK(deploy_volume(&request) == 13);
    memcpy(p + 4, test, sizeof(test));
    for (unsigned i = 0; i < 4; i++) {
        Message truncated = request;
        truncated.service_bytes = base - service + i;
        truncated.n = base + i;
        CHECK(deploy_volume(&truncated) == 13);
    }
    // An ordinary name request and a short buffer must preserve the view.
    // A group worker outside the installation cannot consume it either.
    unsigned name = 2 * (units(&installing.name) + 1);
    CHECK(name == sizeof(u"Task"));
    installing.status[1] = ServiceStarting;
    installing.released = 1;
    installed_args = local;
    Message reply = {.op = ScName, .view = 1};
    CHECK(!sc_name_reply(&reply, FileBytes, &installing.name, 0) && reply.n == name &&
          reply.view == 1 && installed_args.count == 2);
    reply.view = 0;
    CHECK(!own_worker(&installing, &reply, name) && reply.n == name && installed_args.count == 2);
    reply.view = 1;
    CHECK(own_worker(&installing, &reply, name + sizeof(test) - 1) == 122 &&
          installed_args.count == 2);
    CHECK(!own_worker(&installing, &reply, name + sizeof(test)) && reply.view == 3 &&
          reply.n == name + sizeof(test) && !installed_args.count);
    for (unsigned i = 0; i < sizeof(test); i++)
        CHECK(reply.data[name + i] == p[4 + i]);
    reply.view = 1;
    CHECK(!own_worker(&installing, &reply, FileBytes) && reply.n == name && reply.view == 1);
    // Each limit is inclusive. The length check must also run with a
    // complete, terminated over-limit vector, not only truncated input.
    for (unsigned i = 0; i < 2; i++) {
        unsigned bytes = ScArgBytes + 2 * i;
        CHECK(4 + bytes + base <= FileBytes);
        for (unsigned j = 0; j < bytes; j += 2)
            encode(p + 4 + j, 2,
                   (j % 4 == 2 && j < 4 * (ScArgCount - 1)) || j + 2 == bytes ? 0 : 'a');
        request.n = base + 4 + bytes;
        request.service_bytes = request.n - service;
        encode(p, 2, ScArgCount);
        encode(p + 2, 2, bytes);
        CHECK(sc_valid_vector(p + 4, bytes, ScArgCount));
        CHECK(deploy_volume(&request) == (i ? 13 : 0));
    }
    installed_args = local;
    clear_archive();
    CHECK(!installed_args.count && !installed_args.data && !saved_service.name.ch[0]);
    installing = old;
}

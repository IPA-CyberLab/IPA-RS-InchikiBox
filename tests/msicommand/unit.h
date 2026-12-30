// An inert registration may store a suffix. Launching the service needs
// the same approved bytes regardless of the other fields in the request.
static void service_image_args(Message request) {
    ScManagerState old = installing;
    unsigned base = request.n, service = base - request.service_bytes;
    Name expected = {u"--label \"日本 Offline\""};
    unsigned bytes = 2 * units(&expected);
    CHECK(start_installed && base + 2 + 2 * NameUnits <= FileBytes);
    approved_service_args = expected;
    CHECK(deploy_volume(&request) == 193);
    encode(request.data + service + 6, 2, ScImageArgs | 2);
    u8 *p = request.data + base;
    for (unsigned i = 0; i < 2; i++) {
        CHECK(deploy_volume(&request) == 13);
        request.n++;
        request.service_bytes++;
    }
    request.n += bytes;
    request.service_bytes += bytes;
    memcpy(p + 2, expected.ch, bytes);
    const unsigned sizes[] = {0, 1, bytes - 1, bytes + 2, 2 * NameUnits};
    for (unsigned i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        encode(p, 2, sizes[i]);
        CHECK(deploy_volume(&request) == 13);
    }
    encode(p, 2, bytes);
    CHECK(!deploy_volume(&request));
    approved_service_args.ch[2] = 'L';
    CHECK(deploy_volume(&request) == 193);
    approved_service_args = (Name){0};
    CHECK(deploy_volume(&request) == 193);
    start_installed = 0;
    CHECK(!deploy_volume(&request));
    const u16 invalid[] = {0, 9, 13, 127, 0xd800, 0xdfff};
    for (unsigned i = 0; i < sizeof invalid / sizeof *invalid; ++i) {
        encode(p + 4, 2, invalid[i]);
        CHECK(deploy_volume(&request) == 13);
    }
    // Counted field on the wire has no terminator.
    request.n = base + 2 + 2 * NameUnits;
    request.service_bytes = request.n - service;
    for (unsigned i = 0; i < NameUnits; ++i)
        encode(p + 2 + 2 * i, 2, 'Z');
    encode(p, 2, 2 * NameUnits);
    CHECK(deploy_volume(&request) == 13);
    request.n -= 2;
    request.service_bytes -= 2;
    encode(p, 2, 2 * (NameUnits - 1));
    CHECK(!deploy_volume(&request));
    CHECK(!installed_args.count && !installed_args.data && !saved_service.name.ch[0]);
    installing = old;
    start_installed = 1;
}

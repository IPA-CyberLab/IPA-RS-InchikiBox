static void command_records(ScRecord r) {
    u8 buf[ScRecordBytes + IdentityHeader] = {0};
    r.command = (Name){u"--label \"日本 Offline\""};
    for (unsigned variant = 0; variant < 3; variant++) {
        if (variant == 1)
            r.protection = (ScProtection){0};
        if (variant == 2)
            for (unsigned i = 0; i < NameUnits - 1; ++i)
                r.command.ch[i] = 'x';
        unsigned size = 2 * (units(&r.command) + 1);
        saved_service = r;
        unsigned end = save_service_record(buf, 0);
        CHECK(end <= ScRecordBytes && buf[7] == 5);
        u8 *length = buf + ScRecordHeader + 8;
        unsigned used = end + IdentityHeader;
        CHECK(decode(length, 2) == size);
        saved_service = (ScRecord){0};
        for (unsigned i = 8; i < used; ++i)
            CHECK(scan_service_record(buf, 0, i) == ~0u);
        for (unsigned i = 0; i < 2 * NameUnits + 4; ++i) {
            if (i == size)
                continue;
            encode(length, 2, i);
            CHECK(scan_service_record(buf, 0, used) == ~0u);
        }
        encode(length, 2, size);
        buf[18] = 0;
        CHECK(scan_service_record(buf, 0, used) == ~0u);
        buf[18] = 1;
        buf[end - 2] = 1;
        CHECK(scan_service_record(buf, 0, used) == ~0u);
        buf[end - 2] = 0;
        encode(buf + end - size + 2, 2, 0);
        CHECK(scan_service_record(buf, 0, used) == ~0u);
        encode(buf + end - size + 2, 2, r.command.ch[1]);
        CHECK(!saved_service.name.ch[0] && scan_service_record(buf, 0, used) == end);
        CHECK(same_name(&saved_service.command, &r.command));
        CHECK(saved_service.protection.dacl == r.protection.dacl &&
              saved_service.protection.sacl == r.protection.sacl);
        if (!variant)
            CHECK(sc_permits(&saved_service.protection, 0, 4) &&
                  !sc_permits(&saved_service.protection, 0, 32));
    }
}

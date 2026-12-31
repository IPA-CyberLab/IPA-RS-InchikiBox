#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
static _Noreturn void fail(const char *s, u64 value) {
    say(s);
    hex(value);
    quit(254);
}
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__ % 255 + 1);                                                              \
    } while (0)
static void dispatch_budget(void) {
    Allowance limit = {.left = IrpHeader + Chunk};
    CHECK(!debit_irp(&limit, Chunk + 1) && !debit_irp(&limit, ~0u) && !limit.spent);
    CHECK(debit_irp(&limit, Chunk) && !limit.left && limit.spent == IrpHeader + Chunk);
    CHECK(!debit_irp(&limit, 0));
    limit = (Allowance){.left = IrpHeader + 1};
    CHECK(!debit_irp(&limit, 2) && debit_irp(&limit, 0) && limit.left == 1);
    // Ask through the real broker channel. Rechecking a pending request
    // must not debit, and a completed reply must not be delivered twice.
    Channel *driver = &channels[1];
    CHECK(!call(Pipe2, driver->reply, 0, 0));
    device_mode = bus.ready = 1;
    for (unsigned n = 0; n <= Chunk; n += 4) {
        driver->budget = (Allowance){.left = 1 + IrpHeader + n};
        driver->pending = (Message){.op = NextIrp, .n = IrpHeader + Chunk};
        handle_request(1);
        CHECK(driver->budget.spent == 1);
        issue_irp();
        CHECK(driver->budget.spent == 1);
        queue_irp(IrpWrite, n, 0, 0);
        issue_irp();
        CHECK(!driver->budget.left && driver->budget.spent == 1 + IrpHeader + n && bus.sent);
        issue_irp();
        Message packet_data;
        CHECK(packet(Read, driver->reply[0], &packet_data, 1) && packet_data.n == IrpHeader + n);
        bus.busy = 0;
    }
    call(Close, driver->reply[0], 0, 0);
    call(Close, driver->reply[1], 0, 0);
    *driver = (Channel){0};
    memset(&bus, 0, sizeof bus);
    device_mode = 0;
}
static void completion_events(Channel *app) {
    Message foreign = {.op = OpenEvent, .a = 1, .b = 1};
    object_request(1, &foreign);
    CHECK(foreign.value && !lookup(0, foreign.value));
    SyncObject *isolated = lookup(1, foreign.value)->sync;
    CHECK(isolated && isolated->signaled);
    unsigned h = add_device_handle(0);
    CHECK(h);
    Message read = {.op = NativeDevice,
                    .value = h,
                    .c = IrpRead,
                    .b = 1,
                    .a = 7,
                    .offset_high = 2,
                    .device_event = foreign.value};
    app->pending = read;
    Message reply;
    CHECK(device_user(app) && !bus.busy && !bus.event && isolated->signaled);
    CHECK(packet(Read, app->reply[0], &reply, 1) && !reply.value && reply.error == 6 &&
          !reply.notices);
    Message own = {.op = OpenEvent, .a = 1, .b = 1};
    object_request(0, &own);
    CHECK(own.value && lookup(0, own.value));
    SyncObject *local = lookup(0, own.value)->sync;
    CHECK(local && local != isolated && local->signaled);
    read.device_event = own.value;
    read.c = IrpFlush;
    app->pending = read;
    CHECK(device_user(app) && !bus.busy && local->signaled && !bus.event);
    CHECK(packet(Read, app->reply[0], &reply, 1) && reply.error == 87);
    read.c = IrpRead;
    app->pending = read;
    CHECK(device_user(app) && bus.busy && !local->signaled && isolated->signaled);
    CHECK(bus.event == local && bus.offset == 0x200000007ul);
    bus.sent = 1;
    complete_irp(&(Message){.op = CompleteIrp, .value = IrpRead, .b = 1, .n = 1, .data = {'D'}});
    CHECK(!bus.busy && !bus.event && bus.position == 0x200000008ul && local->signaled);
    CHECK(packet(Read, app->reply[0], &reply, 1) && reply.value && !reply.a && reply.n == 1 &&
          reply.data[0] == 'D' && !reply.notices);
    local->signaled = 0;
    read.device_event = 0;
    app->pending = read;
    CHECK(device_user(app) && bus.busy && !bus.event);
    bus.sent = 1;
    complete_irp(&(Message){.op = CompleteIrp, .value = IrpRead, .a = 0xc000000d});
    CHECK(packet(Read, app->reply[0], &reply, 1) && reply.a == 0xc000000d && !local->signaled);
    CHECK(!drop_device_handle(h) && !bus.refs);
}
static void interface_fields(void) {
    PnpFields test = {.count = PnpFieldLimit}, copy = {0};
    u8 packet_bytes[PnpFieldBytes];
    for (unsigned i = 0; i < test.count; i++) {
        PnpField *v = test.values + i;
        v->key[0] = 1;
        v->key[16] = i + 2;
        v->type = PnpFieldText;
        v->size = sizeof v->data;
        for (unsigned j = 0; j < v->size - 2; j += 2)
            encode(v->data + j, 2, 0x30a1 + i);
    }
    unsigned n = pack_pnp_fields(packet_bytes, &test);
    CHECK(n == sizeof packet_bytes && unpack_pnp_fields(&copy, packet_bytes, n));
    CHECK(copy.count == test.count && find_pnp_field(&copy, test.values[3].key) == 3);
    CHECK(field_bytes_equal(copy.values[3].data, test.values[3].data, PnpFieldData));
    CHECK(!unpack_pnp_fields(&copy, packet_bytes, n - 1));
    CHECK(!unpack_pnp_fields(&copy, packet_bytes, n + 1));
    packet_bytes[n - 1] = 1;
    CHECK(!unpack_pnp_fields(&copy, packet_bytes, n));
    packet_bytes[n - 1] = 0;
    packet_bytes[16] = 3;
    CHECK(!unpack_pnp_fields(&copy, packet_bytes, n));
    packet_bytes[16] = 2;
    encode(packet_bytes + PnpFieldKey + 4, 4, 3);
    CHECK(!unpack_pnp_fields(&copy, packet_bytes, n));
    encode(packet_bytes + PnpFieldKey + 4, 4, PnpFieldData);
    memcpy(packet_bytes, interface_namespace.data, 16);
    CHECK(!unpack_pnp_fields(&copy, packet_bytes, n));
    CHECK(copy.count == test.count && find_pnp_field(&copy, test.values[0].key) == 0);
    CHECK(unpack_pnp_fields(&copy, packet_bytes, 0) && !copy.count);
}
static void node_budget(void) {
    // The receive buffer advertises room for four maximum-size values.
    // A blank PDO still costs 17 units, irrespective of that capacity.
    static Registry keys;
    registry = &keys;
    pnp_mode = device_mode = bus.ready = 1;
    Channel *app = channels, *driver = channels + 1;
    CHECK(!call(Pipe2, app->reply, 0, 0) && !call(Pipe2, driver->reply, 0, 0));
    Message reply;
    app->budget = (Allowance){.left = 17 * 120};
    for (unsigned i = 0; i < 120; i++) {
        app->pending = (Message){.op = QueryNodeFields, .n = PnpFieldBytes};
        handle_request(0);
        CHECK(packet(Read, app->reply[0], &reply, 1) && reply.value && !reply.n);
    }
    CHECK(!app->budget.left && app->budget.spent == 17 * 120);
    // The largest 32 value names leave exactly 64 bytes of metadata.
    // A 44-byte node record fits. A 76-byte replacement must be rejected.
    for (unsigned i = 0; i < ValueLimit; i++) {
        RegistryValue *v = keys.values + i;
        v->key = 1;
        v->size = ValueBytes;
        for (unsigned j = 0; j < NameUnits - 1; j++)
            v->name.ch[j] = 'A' + i;
    }
    PnpFields candidate = {.count = 1};
    for (unsigned i = 0; i < 2; i++) {
        PnpField *v = candidate.values + i;
        v->key[0] = 1;
        v->key[16] = i + 2;
        v->type = PnpFieldNumber;
        v->size = 4;
        v->data[0] = 42 + i;
    }
    bus.sent = bus.busy = 1;
    bus.major = IrpWrite;
    for (unsigned step = 0; step < 3; step++) {
        if (step == 1) {
            candidate.count = 2;
            candidate.values[0].data[0] = 93;
        }
        if (step == 2)
            keys.values[0].size -= 12;
        state_dirty = 0;
        driver->pending = (Message){.op = PublishNodeFields};
        unsigned bytes = pack_pnp_fields(driver->pending.data, &candidate);
        driver->pending.n = bytes;
        driver->budget = (Allowance){.left = bytes + 1};
        handle_request(1);
        CHECK(!driver->budget.left && packet(Read, driver->reply[0], &reply, 1) &&
              reply.value == (step != 1) && state_dirty == (step != 1));
        unsigned count = step == 2 ? 2 : 1;
        app->budget = (Allowance){.left = 17 + 32 * count};
        app->pending = (Message){.op = QueryNodeFields, .n = PnpFieldBytes};
        handle_request(0);
        PnpFields out;
        CHECK(!app->budget.left && packet(Read, app->reply[0], &reply, 1) && reply.value &&
              unpack_pnp_fields(&out, reply.data, reply.n));
        CHECK(out.count == count && out.values[0].data[0] == (step == 2 ? 93 : 42));
    }
    RegistryValue *v = keys.values;
    CHECK(value_room(&keys.node, v, v, &v->name, v->size));
    CHECK(!value_room(&keys.node, v, v, &v->name, v->size + 1));
    for (unsigned i = 0; i < 2; ++i) {
        call(Close, channels[i].reply[0], 0, 0);
        call(Close, channels[i].reply[1], 0, 0);
        channels[i] = (Channel){0};
    }
    registry = 0;
    state_dirty = device_mode = pnp_mode = 0;
    memset(&bus, 0, sizeof bus);
}
static void interface_paths(Channel *app) {
    Message m = {.op = OpenDisk, .c = 3, .n = PnpBytes};
    Message nt = {.op = NativeDeviceOpen, .a = 0x100003, .c = 32, .n = PnpBytes - 8};
    u16 text[PnpUnits + 1];
    memset(&bus, 0, sizeof bus);
    pnp_name(&bus.interface_class, 0, text);
    memcpy(m.data, text, PnpBytes);
    CHECK(!device_path(&m) && check_open(&m) == 2);
    pnp_mode = device_mode = 1;
    CHECK(device_path(&m) && check_open(&m) == 2);
    bus.ready = 1;
    for (unsigned t = 0; t < 32; ++t) {
        for (unsigned j = 0; j < sizeof bus.interface_class.data; ++j)
            bus.interface_class.data[j] = t * 77 + j * 19;
        app->pending = (Message){.op = QueryInterfaceClass, .n = 16};
        CHECK(device_user(app));
        Message reply;
        CHECK(packet(Read, app->reply[0], &reply, 1) && reply.op == QueryInterfaceClass &&
              reply.value == 1 && reply.n == 16);
        ComGuid found;
        memcpy(found.data, reply.data, 16);
        CHECK(interface_equal(&found, &bus.interface_class));
        pnp_name(&found, 0, text);
        memcpy(m.data, text, PnpBytes);
        memcpy(nt.data, m.data + 8, nt.n);
        CHECK(device_path(&m) && !check_open(&m) && !check_open(&nt));
        nt.value = 1;
        CHECK(check_open(&nt) == 2);
        nt.value = 0;
        m.data[8] = 'r';
        CHECK(device_path(&m) && !check_open(&m));
        m.data[4] = '.';
        CHECK(check_open(&m) == 2);
        m.data[4] = '?';
        m.n--;
        CHECK(!device_path(&m) && check_open(&m) == 2);
        m.n++;
        for (unsigned j = 0; j < 16; ++j) {
            found.data[j] ^= 1;
            pnp_name(&found, 0, text);
            memcpy(m.data, text, PnpBytes);
            CHECK(device_path(&m) && check_open(&m) == 2);
            found.data[j] ^= 1;
        }
    }
    bus.done = 1;
    CHECK(check_open(&nt) == 2);
}
void boot(void) {
    interface_fields();
    dispatch_budget();
    node_budget();
    // The device has one open file object. Aliases have independent
    // attributes and share the same IRP queue and byte position.
    u64 h = add_device_handle(0);
    CHECK(device_handle(h) && !device_handle(h + 1) && !device_handle(h + 4));
    CHECK(!device_handle(h + (1ul << 32)) && !device_handle(0));
    Message copy = {.op = CopyHandle, .value = h, .a = 1};
    device_attributes(&copy);
    u64 alias = copy.value;
    CHECK(alias != h && bus.refs == 2 && device_handle(alias));
    Message info = {.op = HandleAttributes, .value = alias, .a = 3, .b = 2};
    device_attributes(&info);
    CHECK(info.value == 1 && info.a == ProtectClose);
    CHECK(drop_device_handle(alias) == 6 && bus.refs == 2);
    CHECK(!drop_device_handle(h) && bus.refs == 1 && !device_handle(h));
    CHECK(drop_device_handle(h) == 6);
    info = (Message){.op = HandleAttributes, .value = alias, .a = 2};
    device_attributes(&info);
    CHECK(info.value == 1 && !info.a && !drop_device_handle(alias) && !bus.refs);
    u32 numbers[OpenCount];
    for (unsigned i = 0; i < OpenCount; i++) {
        numbers[i] = add_device_handle(0);
        CHECK(numbers[i] && numbers[i] != h && numbers[i] != alias);
    }
    CHECK(!add_device_handle(0) && bus.refs == OpenCount);
    for (unsigned i = 0; i < OpenCount; i++)
        CHECK(!drop_device_handle(numbers[i]));
    CHECK(!bus.refs);
    for (unsigned i = 0; i < 512; i++) {
        u64 id = add_device_handle(0);
        CHECK(id >= DeviceTags && !device_handle(h) && !device_handle(alias) &&
              !device_handle(numbers[0]));
        CHECK(device_handle(id) && !device_handle(id + (1ul << 32)) && !drop_device_handle(id));
    }
    // Independent session for the dispatch tests below.
    bus.opened = 0;
    memset(device_tags, 0, sizeof device_tags);
    bus.name.ch[0] = 'x';
    bus.type = 0x8021;
    Message m = {.op = OpenDisk,
                 .n = 10,
                 .c = 3,
                 .a = 1,
                 .data = {'\\', 0, '\\', 0, '.', 0, '\\', 0, 'X', 0}};
    CHECK(check_open(&m) == 2);
    bus.ready = 1;
    CHECK(device_path(&m) && !check_open(&m));
    m.value = FirstFile;
    CHECK(!device_path(&m));
    m.value = 0;
    m.c |= NativeOpen;
    CHECK(!device_path(&m));
    m.c = 3;
    m.data[8] = '.';
    CHECK(check_open(&m) == 2);
    m.data[8] = 'x';
    m.n = 2;
    CHECK(check_open(&m) == 2);
    // The DOS link and the device itself need not share a name.
    bus.device.ch[0] = 'y';
    Message nt = {.op = NativeDeviceOpen, .a = 0x100003, .b = 3, .c = 32, .n = 2, .data = {'X', 0}};
    CHECK(!check_open(&nt));
    nt.value = 1;
    CHECK(check_open(&nt) == 2);
    nt.data[0] = 'Y';
    nt.c = 96;
    CHECK(!check_open(&nt));
    nt.value = 0;
    CHECK(check_open(&nt) == 2);
    nt.value = 2;
    CHECK(check_open(&nt) == 87);
    nt.value = 1;
    nt.c = 33;
    CHECK(check_open(&nt) == 87);
    nt.c = 32;
    nt.a |= 0x80000000u;
    CHECK(check_open(&nt) == 87);
    nt.a = 0x100003;
    nt.n = 4;
    nt.data[2] = '\\';
    CHECK(check_open(&nt) == 2);
    m.n = 10;
    CHECK(add_device_handle(0));
    CHECK(check_open(&m) == 5);
    // A native request from the user cannot issue lifecycle operations.
    bus.access = 3;
    unsigned forbidden[] = {IrpCreate, IrpClose, IrpCleanup, UnloadDriver, 0x10003};
    for (unsigned i = 0; i < sizeof forbidden / sizeof *forbidden; i++) {
        m = (Message){.op = NativeDevice, .c = forbidden[i]};
        CHECK(device_command(&m) == 87 && !bus.busy);
    }
    m = (Message){.op = NativeDevice, .c = IrpRead, .n = 2, .b = 4};
    CHECK(device_command(&m) == 87 && !bus.busy);
    m.c = IrpWrite;
    CHECK(device_command(&m) == 87 && !bus.busy);
    m.c = IrpFlush;
    CHECK(device_command(&m) == 87 && !bus.busy);
    m = (Message){.op = NativeDevice, .c = IrpRead, .b = Chunk + 1};
    CHECK(device_command(&m) == 87 && !bus.busy);
    m.b = Chunk;
    m.offset_high = 0x7fffffffu;
    m.a = 0xfffffff0u;
    CHECK(device_command(&m) == 87 && !bus.busy);
    m.offset_high = m.a = 0xffffffffu;
    CHECK(device_command(&m) == 50 && !bus.busy);
    m.a = 0xfffffffeu;
    bus.position = 0x200000010ul;
    CHECK(!device_command(&m) && bus.busy && bus.major == IrpRead && bus.offset == bus.position &&
          bus.output == Chunk && !bus.input);
    bus.busy = 0;
    m = (Message){.op = NativeDevice, .c = IrpWrite, .n = 7, .a = 11, .offset_high = 1};
    CHECK(!device_command(&m) && bus.busy && bus.major == IrpWrite && bus.offset == 0x10000000bul &&
          bus.input == 7 && !bus.output);
    bus.busy = 0;
    bus.access = 1;
    m = (Message){.op = DeviceControl, .a = 0x80216000, .n = 8, .b = 12};
    CHECK(!check_control(&m));
    m.a |= 2;
    CHECK(check_control(&m) == 50);
    m.a = 0x80216000 | 0x8000;
    CHECK(check_control(&m) == 5);
    bus.access = 3;
    CHECK(!check_control(&m));
    m.b = Chunk + 1;
    CHECK(check_control(&m) == 87);
    m = (Message){.op = CompleteIrp, .value = IrpControl, .b = 8, .n = 8};
    CHECK(!valid_completion(&m));
    queue_irp(IrpControl, 4, 8, 0x80216000);
    CHECK(!valid_completion(&m));
    bus.sent = 1;
    CHECK(valid_completion(&m));
    bus.busy = 0; // a completion already delivered to its caller
    CHECK(!valid_completion(&m));
    bus.busy = 1;
    m.n = m.b = 9;
    CHECK(!valid_completion(&m));
    m.n = m.b = 2;
    m.a = 0xc0000023;
    CHECK(!valid_completion(&m));
    m.n = m.b = 0;
    CHECK(valid_completion(&m));
    m.a = 0x103;
    CHECK(!valid_completion(&m));
    bus.major = IrpWrite;
    m.a = 0;
    CHECK(!valid_completion(&m));
    m.value = IrpWrite;
    m.b = 4;
    CHECK(valid_completion(&m));
    m.n = 4;
    CHECK(!valid_completion(&m));
    m.n = 0;
    m.b = 5;
    CHECK(!valid_completion(&m));
    bus.major = IrpClose;
    m.value = IrpClose;
    m.n = m.b = 1;
    bus.output = 0;
    CHECK(!valid_completion(&m));
    // A rejected NT open preserves driver-defined status bits. It must
    // neither allocate a handle nor confuse the original desired access
    // with a completion if the broker rejects a name before dispatch.
    bus.refs = bus.opened = bus.busy = 0;
    memset(bus.flags, 0, sizeof bus.flags);
    Channel *app = channels;
    app->pid = 1;
    CHECK(!call(Pipe2, app->reply, 0, 0));
    app->pending =
        (Message){.op = NativeDeviceOpen, .a = 0x100003, .b = 3, .c = 32, .n = 2, .data = {'z', 0}};
    CHECK(device_user(app) && !bus.busy && !bus.refs);
    CHECK(packet(Read, app->reply[0], &m, 1) && m.value == ~0ul && !m.a && m.error == 2);
    app->pending =
        (Message){.op = NativeDeviceOpen, .a = 0x100003, .b = 3, .c = 32, .n = 2, .data = {'x', 0}};
    CHECK(device_user(app) && bus.busy && bus.major == IrpCreate);
    bus.sent = 1;
    complete_irp(&(Message){.op = CompleteIrp, .value = IrpCreate, .a = 0xe05700abu});
    CHECK(packet(Read, app->reply[0], &m, 1) && m.value == ~0ul && m.a == 0xe05700abu);
    CHECK(!bus.refs && !bus.opened && !bus.busy);
    completion_events(app);
    interface_paths(app);
    quit(0);
}

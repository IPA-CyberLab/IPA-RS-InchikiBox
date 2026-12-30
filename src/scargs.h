// The session controller permits one outstanding start. Only its selected
// worker can consume this copy, during the handshake for that start.
// Only string data crosses IPC. The vector cannot select an executable.
enum { ScArgCount = 16, ScArgBytes = 2048, ScVectorBytes = ScArgBytes + NameUnits * 2 };
typedef struct {
    unsigned count, bytes;
    u8 data[ScArgBytes];
} ScArguments;
static ScArguments sc_launch;
// For an installer start, point only into the broker's private prepared
// manifest. No copy enters persisted SCM data or the system service group.
typedef struct {
    const u8 *data;
    unsigned bytes, count;
} ScArgView;
static ScArgView installed_args;
static int sc_valid_vector(const u8 *data, unsigned n, unsigned count) {
    if ((n & 1) || (n && little16(data + n - 2)))
        return 0;
    unsigned strings = 0;
    for (unsigned i = 0; i < n; i += 2)
        strings += !little16(data + i);
    return strings == count;
}
static unsigned sc_start_parameters(const Message *m, unsigned n) {
    if (m->a > ScArgCount || n > ScArgBytes || m->b || m->c || m->view ||
        !sc_valid_vector(m->data, n, m->a))
        return 87;
    if (sc_launch.count)
        return 1061;
    // Driver startup has no ServiceMain and receives no argument vector.
    if (!device_mode) {
        sc_launch.count = m->a;
        sc_launch.bytes = n;
        memcpy(sc_launch.data, m->data, n);
    }
    return 0;
}
static void sc_clear_arguments(void) {
    if (sc_launch.count)
        memset(&sc_launch, 0, sizeof sc_launch);
}
// A normal ScName request returns just the name. A dispatcher also asks
// for the counted startup arguments, including empty strings.
static unsigned sc_reply_vector(Message *m, unsigned capacity, const Name *name, ScArgView args) {
    unsigned size = 2 * (units(name) + 1);
    if (m->view > 1)
        return 87;
    unsigned required = size + (m->view ? args.bytes : 0);
    if (required > capacity)
        return 122;
    memcpy(m->data, name->ch, size);
    if (m->view && args.count) {
        memcpy(m->data + size, args.data, args.bytes);
        m->view += args.count;
    }
    m->n = required;
    m->value = 1;
    return 0;
}
static unsigned sc_name_reply(Message *m, unsigned capacity, const Name *name, int controller) {
    ScArgView args = {0};
    if (controller)
        args = (ScArgView){sc_launch.data, sc_launch.bytes, sc_launch.count};
    unsigned status = sc_reply_vector(m, capacity, name, args);
    if (!status && m->view && controller)
        sc_clear_arguments();
    return status;
}

// The session controller permits one outstanding start. Only its selected
// worker can consume this copy, during the handshake for that start.
// Only string data crosses IPC. The vector cannot select an executable.
enum { ScArgCount = 16, ScArgBytes = 2048, ScVectorBytes = ScArgBytes + NameUnits * 2 };
typedef struct {
    unsigned count, bytes;
    u8 data[ScArgBytes];
} ScArguments;
static ScArguments sc_launch;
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
static unsigned sc_name_reply(Message *m, unsigned capacity, const Name *name, int controller) {
    unsigned size = 2 * (units(name) + 1);
    if (m->view > 1)
        return 87;
    int attached = m->view && controller && sc_launch.count;
    unsigned required = size + (attached ? sc_launch.bytes : 0);
    if (required > capacity)
        return 122;
    memcpy(m->data, name->ch, size);
    if (attached) {
        memcpy(m->data + size, sc_launch.data, sc_launch.bytes);
        m->view += sc_launch.count;
        sc_clear_arguments();
    }
    m->n = required;
    m->value = 1;
    return 0;
}

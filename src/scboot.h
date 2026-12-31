// Explicit automatic-start boot. No transition to Running occurs here:
// the guest's ServiceMain must first report it through SetServiceStatus.
enum { BootStarting = 1, BootServing, BootStopping, BootStopped, BootDrain };
static unsigned boot_phase;
static void sc_boot_begin(void) {
    if (!persistent_service || !scm.installed || live_config.start != 2)
        fail("automatic service not configured", live_config.start);
    scm.status[1] = ServiceStarting;
    scm.status[6] = 2000;
    scm.released = 1;
    scm.deadline = monotonic() + 10000000000ul;
    boot_phase = BootStarting;
}
static void sc_boot_progress(void) {
    unsigned state = scm.status[1];
    if (boot_phase == BootStarting) {
        if (state == ServiceStarting)
            return;
        if (state != ServiceRunning || !scm.connected || !scm.registered || !(scm.status[2] & 1) ||
            scm.status[3] || scm.status[4])
            fail("automatic service startup failed", state);
        boot_phase = BootServing;
        scm.deadline = 0;
        if (!exact(Write, channels[0].reply[1], "!", 1))
            fail("automatic service startup barrier", 0);
    } else if ((boot_phase == BootServing || boot_phase == BootDrain) && state != ServiceRunning)
        fail("automatic service stopped before client", state);
}
// Internal commands cannot be submitted by ControlService. The dispatcher
// receives the reason, never a pointer into the broker or a window handle.
enum {
    ScViewerUp = 0x10000000 | (RemoteConnect << 8) | ScSessionChange,
    ScViewerDown = 0x10000000 | (RemoteDisconnect << 8) | ScSessionChange
};
static int sc_session_command(u32 command) {
    return command == ScViewerUp || command == ScViewerDown;
}
static void sc_boot_stop(void) {
    scm.control = 1;
    scm.deadline = monotonic() + 10000000000ul;
    boot_phase = BootStopping;
}
static int sc_session_change(unsigned change) {
    if (boot_phase != BootServing || !(scm.status[2] & ScAcceptSession))
        return 1;
    // Single outstanding callback. Hold the next transition on the same
    // ordered pipe until the handler has returned and acknowledged it.
    if (scm.control || scm.issued)
        return 0;
    scm.control = change == RemoteConnect ? ScViewerUp : ScViewerDown;
    scm.deadline = monotonic() + 10000000000ul;
    return 1;
}
static unsigned sc_session_reply(Message *m) {
    if (boot_phase != BootServing && boot_phase != BootDrain)
        return 87;
    if (m->a)
        fail("service rejected session notification", m->a);
    scm.control = scm.issued = 0;
    scm.deadline = 0;
    if (boot_phase == BootDrain)
        sc_boot_stop();
    m->value = 1;
    return 0;
}
static void sc_boot_exit(unsigned slot) {
    if (!slot) {
        if (boot_phase != BootServing || scm.status[1] != ServiceRunning || !(scm.status[2] & 1) ||
            ((scm.control || scm.issued) && !sc_session_command(scm.control)))
            fail("automatic service unavailable at shutdown", boot_phase);
        if (scm.control)
            boot_phase = BootDrain;
        else
            sc_boot_stop();
    } else {
        if (boot_phase != BootStopping || scm.status[1] != ServiceStopped || scm.status[3] ||
            scm.status[4] || scm.control || scm.issued)
            fail("incomplete automatic service shutdown", boot_phase);
        scm.deadline = 0;
        boot_phase = BootStopped;
    }
}

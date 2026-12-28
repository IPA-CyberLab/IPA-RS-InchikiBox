// Explicit automatic-start boot. No transition to Running occurs here:
// the guest's ServiceMain must first report it through SetServiceStatus.
enum { BootStarting = 1, BootServing, BootStopping, BootStopped };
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
    } else if (boot_phase == BootServing && state != ServiceRunning)
        fail("automatic service stopped before client", state);
}
static void sc_boot_exit(unsigned slot) {
    if (!slot) {
        if (boot_phase != BootServing || scm.status[1] != ServiceRunning || !(scm.status[2] & 1) ||
            scm.control || scm.issued)
            fail("automatic service unavailable at shutdown", boot_phase);
        scm.control = 1;
        scm.deadline = monotonic() + 10000000000ul;
        boot_phase = BootStopping;
    } else {
        if (boot_phase != BootStopping || scm.status[1] != ServiceStopped || scm.status[3] ||
            scm.status[4] || scm.control || scm.issued)
            fail("incomplete automatic service shutdown", boot_phase);
        scm.deadline = 0;
        boot_phase = BootStopped;
    }
}

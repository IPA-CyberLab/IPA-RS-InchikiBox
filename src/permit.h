// The launcher's one optional synchronous MSI action. No host path, loader
// search, inherited handles or shell are available to the deferred process.
enum { ProgramIdle, ProgramLoading, ProgramRunning, ProgramReported,
       ProgramComplete, ProgramRejected, ProgramUnused };
typedef struct {
    Name action, file, directory;
    u16 command[512];
    unsigned units, bytes, kind, slot;
    u8 digest[32];
} ProgramPermit;
static ProgramPermit deferred;
static unsigned program_phase;
static int program_worker(unsigned slot) {
    return deferred.slot && deferred.slot == slot;
}
static unsigned service_clients(void) {
    return clients - !!deferred.slot;
}

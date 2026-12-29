// The launcher, never the PE, chooses interactive limits. Only external
// desktop input earns credit. Offline installation has a separate finite
// schedule selected at launch and cannot use the desktop credit path.
// Outstanding credit is capped even if a whole queue is consumed at once.
enum {
    StepBurst = 1000000,
    PipeBurst = 65536,
    StepCredit = 200000,
    PipeCredit = 16384,
    TotalSteps = 128000000,
    TotalPipe = 8 * 1024 * 1024,
    InputLimit = 8192,
    Lifetime = 900,
    InstallSlices = 8,
    InstallSeconds = 30
};
typedef struct {
    u32 left, spent, serial;
} Allowance;
static int interactive;
// The fixed total includes the initial slice. Zero means ordinary limits.
static unsigned install_slices, program_slices;
static Allowance instructions = {.left = StepBurst};
static inline int debit(Allowance *a, u32 cost) {
    if (!cost || cost > a->left)
        return 0;
    a->left -= cost;
    a->spent += cost;
    return 1;
}
static int renew(Allowance *a, u32 next, unsigned burst, unsigned addition, unsigned max) {
    if (!interactive || next != a->serial + 1 || next > InputLimit || a->spent >= max)
        return 0;
    u32 left = a->left + addition;
    if (left > burst)
        left = burst;
    if (left > max - a->spent)
        left = max - a->spent;
    a->left = left;
    a->serial = next;
    return 1;
}

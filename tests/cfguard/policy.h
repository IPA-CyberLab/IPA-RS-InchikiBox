typedef void (*Checker)(void);
static void unavailable(void) {
    ExitProcess(39);
}
#pragma section(".rdata$guards", read)
__declspec(allocate(".rdata$guards")) Checker const __guard_check_icall_fptr = unavailable;
#if !defined(__aarch64__) || defined(WITH_DISPATCH_SLOT)
__declspec(allocate(".rdata$guards")) Checker const __guard_dispatch_icall_fptr = unavailable;
#endif
extern const B __guard_fids_table[], __guard_fids_count[], __guard_flags[];
extern const B __guard_iat_table[], __guard_iat_count[];
extern const B __guard_longjmp_table[], __guard_longjmp_count[];
#ifdef INITIAL_COOKIE
static volatile Q cookie = INITIAL_COOKIE;
#else
static volatile Q cookie;
#endif
typedef struct {
    D size;
    B prefix[84];
    volatile Q *cookie;
    B reserved[16];
    Checker const *check, *dispatch;
    const B *table, *count, *flags;
    B integrity[8];
    const B *taken, *taken_count, *jumps, *jump_count;
    B tail[128];
} Config;
_Static_assert(sizeof(Config) == 320 && __builtin_offsetof(Config, check) == 112 &&
                   __builtin_offsetof(Config, flags) == 144 &&
                   __builtin_offsetof(Config, taken) == 160,
               "PE32+ guard offsets");
const Config _load_config_used = {.size = sizeof(Config),
                                  .cookie = &cookie,
                                  .check = &__guard_check_icall_fptr,
#if !defined(__aarch64__) || defined(WITH_DISPATCH_SLOT)
                                  .dispatch = &__guard_dispatch_icall_fptr,
#endif
                                  .table = __guard_fids_table,
                                  .count = __guard_fids_count,
                                  .flags = __guard_flags,
                                  .taken = __guard_iat_table,
                                  .taken_count = __guard_iat_count,
                                  .jumps = __guard_longjmp_table,
                                  .jump_count = __guard_longjmp_count};

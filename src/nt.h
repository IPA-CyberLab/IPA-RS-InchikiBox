// Three standard stream objects. Slots outlive CloseHandle and
// are never recycled. Last error is saved in the active guest TEB.
enum { InvalidHandle = 6, AccessDenied = 5, BrokenPipe = 109 };
typedef struct {
    int open, readable;
} Stream;
static Stream streams[] = {{1, 1}, {1, 0}, {1, 0}};
static u64 standard[3] = {4, 8, 12};
static u32 last_error;
// Keep only fixed, public diagnostics for the last unresolved system
// module and export on each thread. No guest address, text or pathname.
typedef struct {
    const char *library, *owner, *symbol, *first_owner, *first_symbol;
    u32 current, failed, code;
} LookupIssue;
static LookupIssue lookup_issues[StackSlots];
// While a reserved DLL is handling process attach, remember the most
// recent Win32 error raised by the runtime. No guest strings or arguments.
static struct {
    u32 active, current, service, code;
    const char *limit;
} attach_issue;
static int error(u32 code) {
    LookupIssue *issue = lookup_issues + running;
    if (code && issue->current) {
        issue->failed = issue->current;
        issue->code = code;
    }
    if (attach_issue.active && code && attach_issue.current) {
        attach_issue.service = attach_issue.current;
        attach_issue.code = code;
        attach_issue.limit = 0;
    }
    last_error = code;
    return 0;
}
// SECURITY_ATTRIBUTES on both LLP64 ABIs has 4 bytes of padding before
// the pointer. A non-default security descriptor cannot be ignored.
static int default_security(u64 address, u32 *inherit) {
    *inherit = 0;
    if (!address)
        return 1;
    const u8 *sa = access_at(address, 24, R);
    if (decode(sa, 4) != 24)
        return error(87);
    if (decode(sa + 8, 8))
        return error(50);
    *inherit = !!decode(sa + 16, 4);
    return 1;
}
static int slot(u64 h) {
    if (h < 4 || h > 12 || h % 4 || !streams[h / 4 - 1].open)
        return -1;
    return h / 4 - 1;
}
static int close_handle(u64 h) {
    int i = slot(h);
    if (i < 0)
        return error(InvalidHandle);
    streams[i].open = 0;
    return 1;
}
static int check_stream(u64 h, int read) {
    int i = slot(h);
    if (i < 0)
        return error(InvalidHandle);
    if (streams[i].readable != read)
        return error(AccessDenied);
    return 1;
}

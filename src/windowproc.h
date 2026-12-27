// CallWindowProc can take an opaque value in place of a code pointer.
// Keep it out of guest memory and host the mapping inside this process.
// Untrusted input is never cast to a host function or dereferenced here.
// Opposite-encoding values obtained from different class queries need
// not compare equal, even when they resolve to the same guest procedure.
enum { WindowQuery, ClassQuery, ClassDescription, ClassUpdate };
typedef struct {
    u64 address;
    unsigned ansi, source;
} WindowProcedure;
enum { ProcedureLimit = 128 };
#define PROCEDURE_KEY 0xfffa000000000000ul
static WindowProcedure saved_procedures[ProcedureLimit];
static unsigned procedure_count;
static u64 visible_procedure(u64 address, unsigned ansi, unsigned caller, unsigned source) {
    if (ansi == caller)
        return address;
    for (unsigned i = 0; i < procedure_count; i++)
        if (saved_procedures[i].address == address && saved_procedures[i].ansi == ansi &&
            saved_procedures[i].source == source)
            return PROCEDURE_KEY + i;
    if (procedure_count == ProcedureLimit)
        return error(8);
    saved_procedures[procedure_count] = (WindowProcedure){address, ansi, source};
    return PROCEDURE_KEY + procedure_count++;
}
// Raw procedures have the caller's encoding. A saved value describes
// the original callee even if its window has since been subclassed.
static int resolve_procedure(u64 value, unsigned caller, WindowProcedure *result) {
    if (value >= PROCEDURE_KEY) {
        u64 slot = value - PROCEDURE_KEY;
        if (slot >= procedure_count)
            return error(87);
        *result = saved_procedures[slot];
    } else
        *result = (WindowProcedure){value, caller, WindowQuery};
    if (control_procedure(result->address)) {
        result->ansi = 0;
        return 1;
    }
    return window_callback(result->address);
}

// The import owner is part of the API identity. All dispatchers must opt in.
enum { Custom, Kernel32, User32, Gdi32, Imm32, Advapi32, Ntdll, NtKernel };
enum {
    StreamCall,
    EventCall,
    LanguageCall,
    ThreadCall,
    WindowCall,
    HeapCall,
    VirtualCall,
    ClipboardCall,
    ImeCall,
    RegistryCall,
    ScheduleCall,
    ModuleCall,
    ServiceCall,
    UnwindCall,
    ExceptionCall,
    ClockCall,
    CalendarCall,
    DiskCall,
    PipeCall,
    SectionCall,
    ProcessCall,
    IoCall,
    DriverCall
};
enum {
#define SERVICE(name, module, count, group) Api##name,
#include "services.def"
#undef SERVICE
    ApiCount
};
static const struct {
    const char *name;
    unsigned module, arity, group;
} services[] = {
#define SERVICE(name, module, count, group) {#name, module, count, group},
#include "services.def"
#undef SERVICE
};
_Static_assert(ApiCount <= 256, "keep gate area below TLS_RETURN");
#define SERVICE(name, module, count, group) _Static_assert(count <= 13, "too many arguments");
#include "services.def"
#undef SERVICE

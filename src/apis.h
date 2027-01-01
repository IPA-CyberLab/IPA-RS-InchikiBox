// The import owner is part of the API identity. All dispatchers must opt in.
#include "imagecount.h"
enum {
    StreamCall,
    ConsoleCall,
    WinsockCall,
    InstallerCall,
    NetworkServiceCall,
    HttpCall,
    DnsCall,
    IpHelperCall,
    OverlapCall,
    PortCall,
    NativeIoCall,
    NativeTextCall,
    NativeSyncCall,
    NativeMemoryCall,
    NativeViewCall,
    TimerCall,
    EventCall,
    LanguageCall,
    ThreadCall,
    PoolCall,
    WindowCall,
    GraphicsCall,
    HeapCall,
    VirtualCall,
    MessageFormatCall,
    ToolhelpCall,
    AtomCall,
    ClipboardCall,
    ImeCall,
    RegistryCall,
    NativeKeyCall,
    ScheduleCall,
    LocalSyncCall,
    AddressCall,
    OnceCall,
    ModuleCall,
    InspectionCall,
    ResourceCall,
    VersionCall,
    OsVersionCall,
    PlatformCall,
    ServiceCall,
    EventLogCall,
    UnwindCall,
    ExceptionCall,
    ClockCall,
    CalendarCall,
    DiskCall,
    VolumeCall,
    LocationCall,
    TemporaryCall,
    PolicyCall,
    NetAdminCall,
    SddlCall,
    TrusteeCall,
    FileSecurityCall,
    SecurityCall,
    CrtCall,
    UniversalCall,
    CrtNumbersCall,
    CrtBoundedCall,
    CrtOrderCall,
    CrtStorageCall,
    CrtStartupCall,
    CrtIoCall,
    CrtLifeCall,
    ByteStringCall,
    CngCall,
    SspiCall,
    TokenCall,
    SidCall,
    IdentityCall,
    ShellCall,
    ShellPathCall,
    PathCchCall,
    RuntimeCall,
    AutomationCall,
    DirectoryCall,
    ComFactoryCall,
    ComIdCall,
    TaskCall,
    WinStringCall,
    WinActivationCall,
    FindCall,
    PipeCall,
    SectionCall,
    ProcessCall,
    EnvironmentCall,
    IoCall,
    DriverCall,
    ConfigManagerCall,
    SessionCall,
    SetupCall
};
enum {
#define SERVICE_AS(id, name, module, count, group) Api##id,
#include "services.def"
#undef SERVICE_AS
    ApiCount
};
static const struct {
    const char *name;
    unsigned module, arity, group;
} services[] = {
#define SERVICE_AS(id, name, module, count, group) {#name, module, count, group},
#include "services.def"
#undef SERVICE_AS
};
// Keep interpreter return tokens outside the entire import address range.
// Neither range has a host-backed executable mapping.
enum { GateStride = 16, GateSlots = 65536, WinArgumentCount = 14 };
#define TLS_RETURN (GATE + GateSlots * GateStride)
#define WINDOW_RETURN (TLS_RETURN + GateStride)
#define THREAD_RETURN (WINDOW_RETURN + GateStride)
#define DISPATCH_GATE (THREAD_RETURN + GateStride)
#define ONCE_RETURN (DISPATCH_GATE + GateStride)
#define LANGUAGE_GATE (ONCE_RETURN + GateStride)
#define APC_RETURN (LANGUAGE_GATE + GateStride)
#define CTRL_GATE (APC_RETURN + GateStride)
_Static_assert((unsigned)ApiCount <= GateSlots, "service and callback ranges overlap");
#define SERVICE_AS(id, name, module, count, group)                                                 \
    _Static_assert(count <= WinArgumentCount, "too many arguments");
#include "services.def"
#undef SERVICE_AS

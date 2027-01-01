#include "copyprogress.h"
#include "searchpath.h"
#include "shellpath.h"
#include "pathcch.h"
#include "console.h"
#include "waittimerapi.h"
#include "poolwork.h"
#include "ipnotify.h"
#include "consolectrl.h"
#include "consoletitle.h"
#include "pipeasync.h"
#include "rangelock.h"
#include "pipeapi.h"
#include "overlapped.h"
#include "netasync.h"
#include "portapi.h"
static u64 invoke(unsigned api, u64 handle, u64 buf, u32 n, u64 count, u64 overlapped) {
    if (screen_range(handle)) {
        if (api == ApiCloseHandle)
            return screen_close(handle);
        if (api == ApiWriteFile)
            return screen_write(handle, buf, n, count, overlapped, 0);
        if (api == ApiReadFile || api == ApiFlushFileBuffers)
            return error(InvalidHandle);
    }
    if (api == ApiCloseHandle && thread_handle_range(handle))
        return close_thread(handle);
    if (api == ApiFlushFileBuffers) {
        Message m = {.op = FlushDisk, .value = handle};
        return pipe_rpc(&m);
    }
    if (api == ApiCloseHandle && handle >= FirstFile) {
        Message m = {.op = CloseObject, .value = handle};
        u64 ok = rpc(&m);
        if (ok && timer_waiting)
            reap_timer_apcs(m.a);
        return ok;
    }
    if (api == ApiCloseHandle)
        return close_handle(handle);
    if (api == ApiGetLastError)
        return last_error;
    if (api == ApiSetLastError) {
        last_error = (u32)handle;
        return 0;
    }
    if (api == ApiGetStdHandle || api == ApiSetStdHandle) {
        u32 index = (u32)-10 - (u32)handle;
        if (index > 2) {
            error(InvalidHandle);
            return api == ApiGetStdHandle ? ~(u64)0 : 0;
        }
        if (api == ApiGetStdHandle)
            return standard[index];
        // SetStdHandle stores the raw value. ReadFile and WriteFile perform
        // the access checks when a stream is actually used.
        standard[index] = buf;
        save(PROCESS_PARAMETERS + 32 + index * 8, 8, buf);
        return 1;
    }
    if (overlapped)
        return overlap_transfer(api, handle, buf, n, count, overlapped, 0);
    if (!count)
        fail("missing byte count", api);
    save(count, 4, 0);
    int reading = api == ApiReadFile;
    if (handle >= FirstFile)
        return file_io(handle, reading, buf, n, count);
    if (!check_stream(handle, reading))
        return 0;
    if (!n)
        return 1;
    io_buffer(buf, n, reading ? W : R);
    Message msg = {.op = reading ? Input : handle == 12 ? ErrorOutput : Output};
    u32 done = 0;
    do {
        msg.n = n - done > FileBytes ? FileBytes : n - done;
        if (!reading)
            copy_buffer(buf + done, msg.data, msg.n, R);
        rpc(&msg);
        if (reading) {
            // A short read is visible to the caller. Waiting for the next
            // fragment would deadlock a request/reply stream.
            if (!msg.n && input_pipe)
                return error(BrokenPipe);
            copy_buffer(buf, msg.data, msg.n, W);
        } else if (!msg.n)
            return error(29);
        done += msg.n;
    } while (!reading && done < n);
    save(count, 4, done);
    return 1;
}
#include "nativekey.h"
#include "nativefile.h"
#include "nativeview.h"
#include "nativesync.h"
#include "platform.h"
#include "temporary.h"
#include "identity.h"
#include "sid.h"
#include "eventapi.h"
#include "token.h"
#include "crtruntime.h"
#include "crtstrings.h"
#include "universal.h"
#include "crtnumbers.h"
#include "crtbounded.h"
#include "crtorder.h"
#include "crtstorage.h"
#include "crtstartup.h"
#include "ucrtio.h"
#include "crtlife.h"
#include "security.h"
#include "namedsecurity.h"
#include "sspi.h"
#include "trustee.h"
#include "sddl.h"
#include "netadmin.h"
#include "lsa.h"
#include "taskmem.h"
#include "winstring.h"
#include "olevalues.h"
#include "runtimeapi.h"
#include "toolhelp.h"
#include "shell.h"
#include "trayapi.h"
#include "comguest.h"
#include "execute.h"
#include "assocquery.h"
#include "comid.h"
#include "comfactory.h"
#include "combridge.h"
#include "winrt.h"
#include "comstream.h"
#include "comlink.h"
#include "comfolder.h"
#include "unwindcall.h"
#include "ads.h"
#include "argv.h"
#include "resources.h"
#include "messageformat.h"
#include "version.h"
#include "msiversion.h"
static void detect_compatibility(void) {
    if (!exe.size[2])
        return;
    ResourceKey type = {.number = 24}, name = {.number = 1};
    u32 saved = last_error;
    const u8 *entry = resource_info(&exe, &type, &name, 0);
    last_error = saved;
    if (entry) {
        u32 rva = decode(entry, 4);
        int level = xml_profile(image_table(&exe, rva, decode(entry + 4, 4)), decode(entry + 4, 4));
        if (level < 0)
            fail("unsupported or invalid application manifest", rva);
        app_level = level;
    }
}
static u64 windows_arguments(unsigned count, u64 *a) {
    u64 sp = reg[4];
    if (arm) {
        if (reg[31] & 15)
            fail("ARM64 SP alignment", reg[31]);
        for (unsigned i = 0; i < count; i++)
            a[i] = i < 8 ? reg[i] : load(reg[31] + 8 * (i - 8), 8);
    } else {
        if ((sp & 15) != 8)
            fail("x64 RSP alignment", sp);
        access_at(sp, 40, R);
        const unsigned ids[] = {1, 2, 8, 9};
        for (unsigned i = 0; i < count; i++)
            a[i] = i < 4 ? reg[ids[i]] : load(sp + 8 * (i + 1), 8);
    }
    return sp;
}
static void windows_return(u64 sp) {
    if (!driver_worker)
        save(TEB + 0x68, 4, last_error);
    if (arm)
        pc = reg[30];
    else {
        pc = load(sp, 8);
        reg[4] += 8;
    }
    if (apcs[running].deliver)
        start_apc();
}
static void com_gateway(void) {
    u64 gate = (pc - COM_GATE) / GateStride;
    if ((pc - COM_GATE) % GateStride || gate >= ComGateCount || !com_methods[gate])
        fail("unpublished COM gate", pc);
    unsigned method = com_methods[gate] - 1;
    unsigned count = com_arity(method);
    if (!com_pages || !count || count > 13)
        fail("unpublished COM method", pc);
    u64 a[13] = {0}, sp = windows_arguments(count, a);
    if (!driver_worker)
        last_error = load(TEB + 0x68, 4);
    reg[0] = com_dispatch(method, a);
    windows_return(sp);
}
static void gateway(void) {
    unsigned id = (pc - GATE) / GateStride;
    if ((pc - GATE) % GateStride || id >= ApiCount || !imports[id])
        fail("unbound import", pc);
    lookup_issues[running].current = id + 1;
    if (attach_issue.active)
        attach_issue.current = id + 1;
    u64 a[WinArgumentCount] = {0}, sp = windows_arguments(services[id].arity, a);
    if (id == ApiExitProcess) {
        exit_process(a[0]);
        return;
    }
    if (id == ApiExitThread) {
        if (nesting)
            fail("thread exit inside window callback", id);
        end_thread(a[0]);
        return;
    }
    if (nesting && !in_action_body() && (id == ApiSleep || id == ApiSleepEx) && (u32)a[0] &&
        (!in_window_body() || (id == ApiSleepEx && (u32)a[1])))
        fail("blocking sleep inside guest callback", id);
    if ((thread_memory & (thread_memory - 1)) && (id == ApiReadFile && a[0] == 4))
        fail("blocking input with multiple threads", id);
    if (!driver_worker)
        last_error = load(TEB + 0x68, 4);
    switch (services[id].group) {
    case AddressCall:
        reg[0] = address_api(id, a);
        break;
    case OnceCall: {
        u64 gate = pc;
        u64 value = once_api(id, a);
        if (threads[running].state == Blocked || pc != gate)
            return;
        reg[0] = value;
        break;
    }
    case LocalSyncCall:
        reg[0] = local_sync_api(id, a);
        break;
    case NativeTextCall:
        reg[0] = rtl_api(id, a);
        break;
    case SetupCall:
        reg[0] = setup_api(id, a);
        break;
    case SessionCall:
        reg[0] = terminal_api(id, a);
        break;
    case ConfigManagerCall:
        reg[0] = config_manager(id, a);
        break;
    case DriverCall:
        reg[0] = driver_api(id, a);
        break;
    case IoCall:
        reg[0] = id == ApiDeviceIoControl ? device_io(a) : dos_status(a[0]);
        break;
    case ProcessCall:
        reg[0] = process_api(id, a);
        break;
    case EnvironmentCall:
        reg[0] = environment_api(id, a);
        break;
    case SectionCall:
        reg[0] = section_api(id, a);
        break;
    case RuntimeCall:
        reg[0] = runtime_api(id, a);
        break;
    case AutomationCall:
        reg[0] = automation_api(id, a);
        break;
    case DirectoryCall:
        reg[0] = directory_api(id, a);
        break;
    case ComFactoryCall:
        reg[0] = com_factory_api(id, a);
        break;
    case ComIdCall:
        reg[0] = com_id_api(id, a);
        break;
    case WinActivationCall:
        reg[0] = rt_activation(id, a);
        break;
    case WinStringCall:
        reg[0] = win_string_api(id, a);
        break;
    case TaskCall:
        if (id == ApiRoInitialize) {
            u32 type = a[0];
            reg[0] =
                type > 1 ? 0x80070057 : apartment_api(ApiCoInitializeEx, (u64[]){0, type ? 0 : 2});
            break;
        }
        if (id == ApiRoUninitialize)
            id = ApiCoUninitialize;
        if (id == ApiCoInitialize || id == ApiCoInitializeEx || id == ApiCoUninitialize ||
            id == ApiCoGetApartmentType) {
            if (id == ApiCoUninitialize && threads[running].com_depth==1)
                com_final_apartment();
            reg[0] = apartment_api(id, a);
            break;
        }
        reg[0] = task_api(id, a);
        break;
    case PathCchCall:
        reg[0] = cch_api(id, a);
        break;
    case ShellPathCall:
        reg[0] = shell_path_call(id, a);
        break;
    case ShellCall:
        if (id == ApiExtractIconExW || id == ApiExtractIconExA) {
            reg[0] = extract_icon_ex(a, id == ApiExtractIconExW);
            break;
        }
        if (id == ApiSHCreateMemStream) {
            reg[0] = shell_memory_stream(a[0], a[1]);
            break;
        }
        if (id == ApiShell_NotifyIconW || id == ApiShell_NotifyIconA ||
            id == ApiShell_NotifyIconGetRect) {
            reg[0] = tray_api(id, a);
            break;
        }
        if (id == ApiSHGetDesktopFolder || id == ApiSHGetPathFromIDListW) {
            reg[0] = shell_object_api(id, a);
            break;
        }
        if (id == ApiIUnknown_QueryService) {
            reg[0] = unknown_service(a);
            break;
        }
        if (id == ApiAssocQueryStringW || id == ApiAssocQueryStringA) {
            reg[0] = assoc_query(a, id == ApiAssocQueryStringW);
            break;
        }
        if (id == ApiFindExecutableW || id == ApiFindExecutableA) {
            reg[0] = find_executable(a, id == ApiFindExecutableW);
            break;
        }
        if (id == ApiShellExecuteW || id == ApiShellExecuteA || id == ApiShellExecuteExW ||
            id == ApiShellExecuteExA) {
            reg[0] = execute_api(id, a);
            break;
        }
        reg[0] = id == ApiCommandLineToArgvW
                     ? command_vector(a[0], a[1], image_paths + process_slot())
                     : shell_api(id, a);
        break;
    case PolicyCall:
        reg[0] = policy_api(id, a);
        break;
    case NetAdminCall:
        reg[0] = netadmin_api(id, a);
        break;
    case SddlCall:
        reg[0] = sddl_api(id, a);
        break;
    case TrusteeCall:
        reg[0] = trustee_api(id, a);
        break;
    case FileSecurityCall:
        reg[0] = file_security_api(id, a);
        break;
    case SecurityCall:
        reg[0] = security_api(id, a);
        break;
    case ByteStringCall:
        reg[0] = crt_string_api(id, a);
        break;
    case CrtStartupCall:
        reg[0] = crt_startup_api(id, a);
        break;
    case CrtStorageCall:
        reg[0] = crt_storage_api(id, a);
        break;
    case CrtOrderCall:
        reg[0] = crt_order_api(id, a);
        break;
    case CrtBoundedCall:
        reg[0] = crt_bounded_api(id, a);
        break;
    case CrtNumbersCall:
        reg[0] = number_api(id, a);
        break;
    case UniversalCall:
        reg[0] = universal_api(id, a);
        break;
    case CrtLifeCall: {
        u64 value;
        if (!crt_lifecycle(id, a, &value))
            return;
        reg[0] = value;
        break;
    }
    case CrtIoCall:
    case CrtCall: {
        u64 value = services[id].group == CrtIoCall ? ucrt_io(id, a) : crt_api(id, a);
        if (crt_reenter[running])
            return;
        reg[0] = value;
        break;
    }
    case SspiCall:
        reg[0] = sspi_api(id, a);
        break;
    case CngCall:
        reg[0] = cng_api(id, a);
        break;
    case TokenCall:
        reg[0] = token_api(id, a);
        break;
    case SidCall:
        reg[0] = sid_api(id, a);
        break;
    case IdentityCall:
        reg[0] = identity_api(id, a);
        break;
    case TemporaryCall:
        reg[0] = temporary_api(id, a);
        break;
    case LocationCall:
        reg[0] = search_or_location(id, a);
        break;
    case FindCall:
        reg[0] = find_api(id, a);
        break;
    case VolumeCall:
        reg[0] = volume_api(id, a);
        break;
    case ConsoleCall:
        reg[0] = console_dispatch(id, a);
        break;
    case DiskCall:
        if (id == ApiCopyFile2)
            reg[0] = copy_file2(a);
        else if (id == ApiCopyFileExA || id == ApiCopyFileExW)
            reg[0] = copy_with_progress(a, id == ApiCopyFileExW);
        else if (id == ApiGetFileType && screen_range(a[0]))
            reg[0] = lookup_screen(a[0], 0) ? 2 : 0;
        else
            reg[0] = disk_api(id, a);
        break;
    case PipeCall: {
        u64 result = pipe_api(id, a);
        if (threads[running].state == Blocked)
            return;
        reg[0] = result;
        break;
    }
    case CalendarCall:
        reg[0] = calendar_api(id, a);
        break;
    case ClockCall:
        reg[0] = clock_api(id, a);
        break;
    case ExceptionCall:
        if (id == ApiRaiseFailFastException)
            guest_fail_fast(a);
        if (id == ApiUnhandledExceptionFilter) {
            reg[0] = unhandled_filter(a[0]);
            break;
        }
        if (id == ApiRaiseException) {
            if ((u32)a[1] > 1)
                fail("unsupported RaiseException flags", (u32)a[1]);
            // Software-origin bit observed at first-chance handler dispatch.
            u32 count = a[2];
            if (count > 15 || (count && !a[3]))
                fail("invalid RaiseException parameters", count);
            const u8 *arguments = count ? access_at(a[3], 8 * count, R) : 0;
            dispatch_exception(a[0], a[1] | 0x80u, count, arguments, pc, caller_pc(), caller_sp(),
                               0);
            return;
        }
        reg[0] = exception_api(id, a);
        break;
    case UnwindCall:
        if (id == ApiRtlUnwindEx || id == ApiRtlUnwind) {
            explicit_unwind(id, a);
            return;
        }
        reg[0] = unwind_api(id, a);
        break;
    case WinsockCall: {
        u64 result = winsock_api(id, a);
        if (threads[running].state == Blocked)
            return;
        reg[0] = result;
        break;
    }
    case IpHelperCall: {
        u64 gate = pc;
        u64 result = iphelper_api(id, a);
        if (pc != gate)
            return;
        reg[0] = result;
        break;
    }
    case DnsCall:
        reg[0] = dnsapi_api(id, a);
        break;
    case HttpCall:
        reg[0] = winhttp_api(id, a);
        break;
    case NetworkServiceCall: {
        u64 result = serviceport_api(id, a);
        if (threads[running].state == Blocked)
            return;
        reg[0] = result;
        break;
    }
    case InstallerCall:
        reg[0] = installer_api(id, a);
        break;
    case EventLogCall:
        reg[0] = event_log_api(id, a);
        break;
    case ServiceCall:
        reg[0] = service_api(id, a);
        break;
    case OsVersionCall:
        reg[0] = os_version_api(id, a);
        break;
    case VersionCall:
        reg[0] = version_api(id, a);
        break;
    case ResourceCall:
        reg[0] = resource_api(id, a);
        break;
    case ModuleCall:
        reg[0] = module_api(id, a);
        break;
    case PlatformCall:
        reg[0] = platform_api(id, a);
        break;
    case InspectionCall:
        reg[0] = inspect_module(id, a);
        break;
    case ScheduleCall:
        if ((id == ApiGetThreadId || id == ApiGetExitCodeThread || id == ApiResumeThread) &&
            object_number(a[0]))
            reg[0] = process_api(id, a);
        else
            reg[0] = schedule_api(id, a);
        break;
    case RegistryCall:
        if (id == ApiRegNotifyChangeKeyValue) {
            int asynchronous = !!(u32)a[4];
            if (!asynchronous && (in_callback || nesting))
                fail("blocking registry notification inside callback", running);
            if (asynchronous && a[3] > 0xfffffffful) {
                reg[0] = 6;
                break;
            }
            Message request = {.op = WatchKey,
                               .value = a[0],
                               .a = a[2],
                               .b = (!!(u32)a[1]) | (asynchronous ? 2u : 0),
                               .c = running,
                               .completion_event = asynchronous ? a[3] : 0};
            reg[0] = rpc(&request);
            if (!reg[0] && !asynchronous)
                reg[0] = block_until(KEY_WAIT_BASE + running, 0, 0xffffffffu);
        } else
            reg[0] = registry_api(id, a);
        break;
    case NativeKeyCall:
    case NativeViewCall:
    case NativeMemoryCall:
    case NativeSyncCall:
    case NativeIoCall: {
        u32 previous = last_error;
        if (services[id].group == NativeKeyCall)
            reg[0] = native_key(id, a);
        else if (services[id].group == NativeViewCall)
            reg[0] = native_view(id, a);
        else if (services[id].group == NativeMemoryCall)
            reg[0] = native_memory(id, a);
        else
            reg[0] = services[id].group == NativeSyncCall ? native_sync(id, a) : native_file(id, a);
        last_error = previous;
        break;
    }
    case PortCall: {
        u32 previous = last_error;
        u64 result = port_api(id, a);
        if (id == ApiNtRemoveIoCompletion)
            last_error = previous;
        if (threads[running].state == Blocked)
            return;
        reg[0] = result;
        break;
    }
    case OverlapCall:
        if (id == ApiReadDirectoryChangesW || id == ApiReadDirectoryChangesExW)
            reg[0] = read_changes(a, id == ApiReadDirectoryChangesExW ? (u32)a[8] : 1);
        else if (id == ApiReadFileEx || id == ApiWriteFileEx)
            reg[0] = overlap_transfer(id, a[0], a[1], a[2], 0, a[3], a[4]);
        else
            reg[0] = overlap_result(id, a);
        break;
    case StreamCall:
        if (id == ApiCreateFile2)
            reg[0] = create_file2(a);
        else if (id == ApiCreateFileW || id == ApiCreateFileA)
            reg[0] = create_file(id == ApiCreateFileW, a[0], a[1], a[2], a[3], a[4], a[5], a[6]);
        else {
            u64 result = invoke(id, a[0], a[1], a[2], a[3], a[4]);
            if (threads[running].state == Blocked)
                return;
            reg[0] = result;
        }
        break;
    case MessageFormatCall:
        reg[0] = format_message_api(id == ApiFormatMessageW, a);
        break;
    case ToolhelpCall:
        reg[0] = toolhelp_api(id, a);
        break;
    case AtomCall:
        reg[0] = atom_api(id, a);
        break;
    case ClipboardCall:
        reg[0] = clipboard_api(id, a, window.hwnd);
        break;
    case ImeCall:
        reg[0] = ime_api(id, a);
        break;
    case GraphicsCall:
        reg[0] = graphics_api(id, a);
        break;
    case WindowCall: {
        u64 result = window_api(id, a);
        if (threads[running].state == Blocked)
            return;
        reg[0] = result;
        break;
    }
    case PoolCall:
        reg[0] = pool_api(id, a);
        break;
    case ThreadCall:
        reg[0] = thread_api(id, a[0], a[1]);
        break;
    case LanguageCall:
        reg[0] = language_api(id, a);
        break;
    case TimerCall:
        reg[0] = waitable_api(id, a);
        break;
    case EventCall:
        if (id == ApiWaitForSingleObject || id == ApiWaitForMultipleObjects ||
            id == ApiWaitForSingleObjectEx || id == ApiWaitForMultipleObjectsEx ||
            id == ApiSignalObjectAndWait)
            reg[0] = wait_objects(id, a);
        else
            reg[0] = sync_api(id, a);
        break;
    case HeapCall:
        reg[0] = heap_api(id, a);
        break;
    case VirtualCall:
        reg[0] = virtual_api(id, a);
        break;
    default:
        fail("unknown service", id);
    }
    windows_return(sp);
    if ((id == ApiStartServiceCtrlDispatcherW || id == ApiStartServiceCtrlDispatcherA) && reg[0]) {
        dispatcher.return_pc = pc;
        pc = DISPATCH_GATE;
    }
}

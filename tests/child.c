// Broker-level checks bypass worker validation to exercise the trust boundary.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
static _Noreturn void fail(const char *s, u64 value) {
    say(s);
    hex(value);
    quit(254);
}
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
static Message launch(void) {
    return (Message){.op = Launch,
                     .a = 2,
                     .b = 4,
                     .n = 10,
                     .value = 4,
                     .data = {'X', 0, 0xe5, 0x65, 0x2c, 0x67}};
}
static Message redirect(u64 in, u64 out, u64 err) {
    Message m = launch();
    m.c = 3;
    encode(m.data + m.n, 8, in);
    encode(m.data + m.n + 8, 8, out);
    encode(m.data + m.n + 16, 8, err);
    m.n += 24;
    return m;
}
static void malformed_startup(u64 in, u64 out, u64 err) {
    // Reuse three approved handles. No partial copy or worker wake-up
    // may occur on a truncated, forged or cross-desktop startup tail.
    const u16 payload[] = {'X', 0, 'A', 'B', 0, 4, 6, 1};
    for (unsigned i = 0; i < 12; i++) {
        Message m = redirect(in, out, err);
        u8 *p = m.data + m.n - 24;
        memmove(p + sizeof payload, p, 24);
        memcpy(p, payload, sizeof payload);
        m.c |= StartExtra;
        m.n += sizeof payload;
        if (i) {
            encode(p + 10, 2, 0);
            encode(p + 12, 2, 10);
            encode(p + 2, 2, 'Y');
        }
        switch (i) {
        case 0:
            break; // desktop X
        case 1:
            encode(p + 14, 2, 10);
            break;
        case 2:
            encode(p + 14, 2, 12);
            break;
        case 3:
            encode(p + 12, 2, 9);
            break;
        case 4:
            encode(p + 12, 2, 306);
            break;
        case 5:
            encode(p + 8, 2, 'C');
            break;
        case 6:
            encode(p + 4, 2, 0);
            break;
        case 7:
            encode(p + 10, 2, 0xffff);
            break;
        case 8:
            encode(p + 12, 2, 28);
            break;
        case 9:
            m.c |= 8;
            break;
        case 10:
            m.c &= ~1u;
            break;
        case 11:
            m.n = 25;
            memmove(m.data + 1, p + sizeof payload, 24);
            break;
        }
        CHECK(process_request(0, &m) == 87 && !launched[1].created && !opens[1]);
    }
}
static Message object(u32 op, u64 h, u32 mask, u32 flags) {
    Message m = {.op = op, .value = h, .a = mask, .b = flags};
    object_request(0, &m);
    return m;
}
static void check_token_boundary(u32 child) {
    Message m = {.op = ProcessInfo, .a = OpenPrimaryToken, .value = child, .b = TokenQuery};
    CHECK(process_request(0, &m) == 5 && !m.value);
    m = (Message){.op = ProcessInfo, .a = OpenPrimaryToken, .value = ~0ul, .b = 2};
    CHECK(process_request(0, &m) == 5 && !m.value);
    m = (Message){.op = ProcessInfo, .a = OpenPrimaryToken, .value = ~0ul, .b = TokenQuery};
    CHECK(!process_request(0, &m) && m.value);
    u64 token = m.value;
    CHECK(!object(CopyHandle, token, 1, 0).value);
    Message policy = {.a = PolicyClose, .value = token};
    CHECK(policy_request(0, &policy) == PolicyBadHandle && lookup(0, token));
    policy = (Message){.a = PolicyOpen, .b = PolicyLookup | PolicyCreate};
    CHECK(policy_request(0, &policy) == PolicyDenied && !policy.value);
    policy = (Message){.a = PolicyOpen, .b = PolicyLookup | PolicyView};
    CHECK(!policy_request(0, &policy) && policy.value);
    u64 lsa = policy.value;
    CHECK(!object(CloseObject, lsa, 0, 0).value);
    policy = (Message){.a = PolicyAdd, .value = lsa, .b = 0, .c = 2};
    u32 original = policy_masks[0];
    CHECK(policy_request(0, &policy) == PolicyDenied && original == policy_masks[0]);
    policy = (Message){.a = PolicyListRights, .value = lsa, .b = PolicyUsers};
    CHECK(policy_request(0, &policy) == PolicyInvalid);
    policy = (Message){.a = PolicyListAccounts, .value = lsa, .c = 3};
    CHECK(policy_request(0, &policy) == PolicyInvalid);
    policy = (Message){.a = PolicyClose, .value = lsa};
    CHECK(policy_request(1, &policy) == PolicyBadHandle);
    m = (Message){.op = ProcessInfo, .a = CheckPrimaryToken, .value = lsa, .b = TokenQuery};
    CHECK(process_request(0, &m) == 6);
    policy = (Message){.a = PolicyClose, .value = lsa};
    CHECK(!policy_request(0, &policy) && !lookup(0, lsa));

    Message check = {.op = ProcessInfo, .a = CheckPrimaryToken, .value = token, .b = TokenQuery};
    m = check;
    CHECK(process_request(1, &m) == 6 && !m.value);
    m = check;
    m.b |= TokenAdjust;
    CHECK(process_request(0, &m) == 5 && !m.value);
    m = check;
    CHECK(!process_request(0, &m) && m.value == 1);
    CHECK(object(CloseObject, token, 0, 0).value);
    CHECK(process_request(0, &check) == 6 && !check.value);
}
// A dormant worker already owns a Linux process, but becomes visible
// only when its parent creates a guest process. Cross-owner handles fail.
static void snapshot_child(void) {
    CHECK(!launched[2].created && launched[3].created && !launched[3].started);
    channels[2].pid = 301;
    channels[3].pid = 401;
    channels[2].thread_mask = channels[3].thread_mask = 1;
    channels[3].thread_total = 1;
    Message m = {.op = QueryPidSession, .a = guest_pid(2)};
    CHECK(task_request(0, &m) == 5 && !m.value);
    m = (Message){.op = QueryPidSession, .a = guest_pid(3), .b = 1};
    CHECK(task_request(0, &m) == 87 && !m.value);
    m = (Message){.op = QueryPidSession, .a = guest_pid(3), .value = 1};
    CHECK(task_request(0, &m) == 87 && !m.value);
    m = (Message){.op = QueryPidSession, .a = guest_pid(3)};
    CHECK(!task_request(0, &m) && m.value && m.b == 1);
    m = (Message){.op = QueryPidSession, .a = guest_pid(0)};
    CHECK(task_request(3, &m) == 5 && !m.value);
    m = (Message){.op = PublishThread, .a = ThreadLimit};
    CHECK(task_request(3, &m) == 87 && channels[3].thread_mask == 1);
    m = (Message){.op = PublishThread, .a = 1};
    CHECK(!task_request(3, &m) && channels[3].thread_mask == 3);
    m = (Message){.op = PublishThread, .a = 1};
    CHECK(task_request(3, &m) == 87 && channels[3].thread_total == 2);
    m = (Message){.op = CaptureTasks, .a = ListProcesses, .n = 1};
    CHECK(task_request(0, &m) == 87 && !m.value && !m.n);
    m = (Message){.op = CaptureTasks, .a = ListProcesses | ListThreads};
    CHECK(!task_request(0, &m) && m.value);
    u64 handle = m.value;
    channels[2].pid = channels[3].pid = 0;
    m = (Message){.op = ReadTasks, .a = ListProcesses, .b = 1, .value = handle};
    CHECK(task_request(3, &m) == 6 && !m.n);
    m = (Message){.op = ReadTasks, .a = ListProcesses, .b = 1, .value = handle};
    CHECK(!task_request(0, &m) && m.a == guest_pid(3) && m.b == guest_pid(0) && m.c == 2 &&
          m.n == 2 && decode(m.data, 2) == 'Z');
    m = (Message){.op = ReadTasks, .a = ListProcesses, .value = handle};
    CHECK(task_request(0, &m) == 18 && !m.n);
    m = (Message){.op = ReadTasks, .a = ListThreads, .b = 1, .value = handle};
    CHECK(!task_request(0, &m) && m.a == guest_tid(guest_pid(3), 0) && m.b == guest_pid(3));
    m = (Message){.op = ReadTasks, .a = ListThreads, .b = 2, .value = handle};
    CHECK(task_request(0, &m) == 87);
    m = (Message){.op = ReadTasks, .a = ListThreads, .value = handle};
    CHECK(!task_request(0, &m) && m.a == guest_tid(guest_pid(3), 1));
    CHECK(object(CopyHandle, handle, 0, 0).error == 50);
    CHECK(object(CloseObject, handle, 0, 0).value == 1);
}
static void check_account_boundary(void) {
    Message request = {
        .op = IdentityCatalog, .a = UserCreate, .n = 2 * CatalogField, .data = {'T'}, .b = 0x202};
    Message m = request;
    CHECK(identity_request(0, &m) == 5 && !m.n);
    m = request;
    CHECK(identity_request(1, &m) == 5 && !m.n);
    m = request;
    m.value = 1;
    CHECK(identity_request(1, &m) == 87 && !m.n);
    m = (Message){.op = IdentityCatalog, .a = DirectoryList, .n = 2};
    CHECK(identity_request(1, &m) == 87 && !m.n);
    m = (Message){.op = IdentityCatalog, .a = DirectoryList};
    CHECK(!identity_request(0, &m) && m.n == DirectoryBytes && m.c == 1);
    for (unsigned i = 0; i < m.n; i++)
        CHECK(!m.data[i]);
    CHECK(!disabled_flags(0x200) && !disabled_flags(0x10202) && disabled_flags(0x222));
    Name test = {0};
    CHECK(identity_label(&test, request.data));
    request.data[CatalogField - 2] = 1;
    CHECK(!identity_label(&test, request.data));
    CHECK(next_rid == DirectoryFirstRid);
    Name words = {u"Domain Users"};
    CHECK(identity_label(&(Name){0}, (const u8 *)words.ch));
    words.ch[0] = ' ';
    CHECK(!identity_label(&(Name){0}, (const u8 *)words.ch));
    words = (Name){u"Remote Desktop Users"};
    CHECK(identity_label(&(Name){0}, (const u8 *)words.ch) &&
          reserved_account(&words) == GroupExists);
    words = (Name){u"Bad."};
    CHECK(!identity_label(&(Name){0}, (const u8 *)words.ch));
    // Even a forged request from a running service cannot link a missing
    // or recycled slot, an alias or an out-of-range bit.
    service_mode = 1;
    CHECK(session_for_slot(0) == 1 && !session_for_slot(1));
    scm.released = scm.registered = 1;
    scm.status[1] = ServiceRunning;
    m = (Message){.op = IdentityCatalog, .a = AliasCreate, .n = 2 * CatalogField, .data = {'A'}};
    CHECK(!identity_request(1, &m) && directory_revision == 2);
    request = (Message){.op = IdentityCatalog,
                        .a = AliasInsert,
                        .n = CatalogField,
                        .data = {'A'},
                        .c = 1,
                        .b = AliasGuest};
    m = request;
    CHECK(identity_request(1, &m) == 1237);
    request.c = 2;
    m = request;
    m.b |= 1;
    CHECK(identity_request(1, &m) == InvalidMember);
    m = request;
    m.b |= 2;
    CHECK(identity_request(1, &m) == MissingMember);
    m = request;
    m.b |= AliasGuest << 1;
    CHECK(identity_request(1, &m) == 87);
    m = request;
    CHECK(identity_request(0, &m) == 5);
    CHECK(!identities[0].links && directory_revision == 2);
    m = request;
    CHECK(!identity_request(1, &m) && identities[0].links == AliasGuest && directory_revision == 3);
    m = request;
    m.c = 3;
    CHECK(identity_request(1, &m) == InAlias && directory_revision == 3);
    scm.status[1] = scm.released = scm.registered = service_mode = 0;
}
static void check_share_boundary(void) {
    Message request = {.op = ShareCatalog, .a = ShareCreate, .n = ShareBytes, .data = {'X'}};
    Message m = request;
    CHECK(share_request(0, &m) == 5 && !m.n);
    m = request;
    CHECK(share_request(1, &m) == 5 && !m.n);
    m = request;
    m.value = 1;
    CHECK(share_request(0, &m) == 87 && !m.n);
    m = request;
    m.n--;
    CHECK(share_request(0, &m) == 87 && !m.n);
    request.a = ShareRead;
    request.n = CatalogField;
    m = request;
    CHECK(share_request(0, &m) == MissingShare && !m.n);
    m = request;
    m.b = 1;
    CHECK(share_request(0, &m) == 5 && !m.n);
    m = request;
    m.data[CatalogField - 1] = 42;
    CHECK(share_request(0, &m) == 123 && !m.n);
    m = request;
    m.data[2] = '$';
    CHECK(share_request(0, &m) == 123);
    m = request;
    m.data[2] = 92;
    m.data[4] = 'Z';
    CHECK(share_request(0, &m) == 123);
    m = request;
    memset(m.data, 'a', CatalogField);
    CHECK(share_request(0, &m) == 123);
    CHECK(!share_named(&(Name){u"X"}));
}
void boot(void) {
    static PipeStore store;
    pipe_store = &store;
    clients = 2;
    check_share_boundary();
    check_account_boundary();
    image_paths[1] = (GuestImage){.path = {'C', ':', '\\', 'x'}, .name = 3, .length = 4};
    Message m = launch();
    CHECK(process_request(0, &m) == 5);
    child_mode = 1;
    m = launch();
    CHECK(process_request(1, &m) == 5);
    m = launch();
    m.value = ~0ul;
    CHECK(process_request(0, &m) == 87 && !launched[1].created);
    m = launch();
    m.data[8] = 1;
    CHECK(process_request(0, &m) == 87 && !launched[1].created);
    m = launch();
    const u16 duplicate[] = u"A=b\0a=c\0";
    memcpy(m.data + 6, duplicate, sizeof duplicate);
    m.value = sizeof duplicate;
    m.n = 6 + sizeof duplicate;
    CHECK(process_request(0, &m) == 87 && !launched[1].created);
    m = launch();
    m.a = 7;
    CHECK(process_request(0, &m) == 87);
    m = launch();
    m.b = 8;
    CHECK(process_request(0, &m) == 87);
    m = launch();
    m.inherit = 0x4000;
    CHECK(process_request(0, &m) == 87 && !launched[1].created);
    m = launch();
    m.data[0] = 'y';
    CHECK(process_request(0, &m) == 2);
    m = launch();
    m.data[2] = m.data[3] = 0;
    CHECK(process_request(0, &m) == 87 && !opens[0] && !launched[1].created);
    for (unsigned i = 0; i < OpenCount - 1; i++)
        handles[0][i].completion = &launched[1].primary;
    opens[0] = OpenCount - 1;
    m = launch();
    CHECK(process_request(0, &m) == 4 && !launched[1].created && opens[0] == OpenCount - 1);
    memset(handles[0], 0, sizeof handles[0]);
    opens[0] = 0;
    // A forged packet must not give the child any capabilities. Leave
    // holes for the parent's write and read ends in the child table.
    Message a = {.op = AnonymousPipe, .inherit = 1}, b = a;
    unsigned initial = broker_handle_count(0);
    object_request(0, &a);
    CHECK(broker_handle_count(0) == initial + 3 && store.anonymous[0].slots == store.instances);
    object_request(0, &b);
    CHECK(broker_handle_count(0) == initial + 5 && !store.anonymous[1].slots);
    CHECK(a.value && b.value && opens[0] == 4);
    u64 in = a.a, out = b.b;
    CHECK(object(HandleAttributes, a.b, 1, 0).value && object(HandleAttributes, b.a, 1, 0).value);
    u64 err = object(CopyHandle, out, 1, 0).value;
    CHECK(err && err != out && object(HandleAttributes, err, 0, 0).a == 1);
    CHECK(object(HandleAttributes, err, 4, 1).error == 87 &&
          object(CopyHandle, 4, 1, 0).error == 6);
    CHECK(object(HandleAttributes, err, 2, 2).a == 3 && object(CloseObject, err, 0, 0).error == 6);
    CHECK(object(HandleAttributes, err, 2, 0).a == 1);
    NamedPipe *rx = lookup(0, in)->pipe, *tx = lookup(0, out)->pipe;
    malformed_startup(in, out, err);
    m = redirect(4, out, err);
    CHECK(process_request(0, &m) == 6);
    m = redirect(in | (1ul << 32), out, err);
    CHECK(process_request(0, &m) == 6);
    m = redirect(in, a.b, err);
    CHECK(process_request(0, &m) == 5);
    m = redirect(out, out, err);
    CHECK(process_request(0, &m) == 5);
    m = redirect(in, out, err);
    m.c = 2;
    CHECK(process_request(0, &m) == 87);
    m = redirect(in, out, err);
    m.n = 22;
    CHECK(process_request(0, &m) == 87);
    CHECK(!opens[1] && !launched[1].created && tx->refs[1] == 2 && rx->refs[0] == 1);
    Message event = {.op = OpenEvent, .inherit = 1};
    object_request(0, &event);
    static SectionStore pages;
    section_store = &pages;
    Message section = {.op = CreateSection, .inherit = 1, .a = 4, .b = 4096};
    object_request(0, &section);
    CHECK(event.value && section.value);
    SyncObject *signal = lookup(0, event.value)->sync;
    Section *page = lookup(0, section.value)->section;
    CHECK(signal->refs == 1 && page->refs == 1 && page->handles == 1);
    // A malformed name or a missing directory must not grant any of
    // the otherwise valid inheritable objects to the suspended process.
    m = launch();
    m.value |= 4ul << 32;
    encode(m.data + m.n, 4, 0x002e002e);
    m.n += 4;
    CHECK(process_request(0, &m) == 87 && !launched[1].created);
    m = launch();
    m.value |= 2ul << 32;
    encode(m.data + m.n, 2, 'D');
    m.n += 2;
    m.c = 1;
    workspace = keyboard_owner = 1;
    CHECK(process_request(0, &m) == 267 && !launched[1].created && !opens[1] && signal->refs == 1);
    CHECK(!child_foreground);
    m = (Message){.op = CreateFolder, .n = 2, .data = {'D', 0}};
    object_request(0, &m);
    CHECK(m.value);
    m = redirect(in, out, err);
    memmove(m.data + m.n - 22, m.data + m.n - 24, 24);
    encode(m.data + m.n - 24, 2, 'D');
    m.n += 2;
    m.value |= 2ul << 32;
    const u16 launch_info[] = {0x65e5, 0x672c, 0, 0, 6, 5};
    u8 *info = m.data + m.n - 24;
    memmove(info + sizeof launch_info, info, 24);
    memcpy(info, launch_info, sizeof launch_info);
    m.n += sizeof launch_info;
    m.c |= StartExtra;
    m.inherit = 0x8003;
    CHECK(!process_request(0, &m) && launched[1].created && !launched[1].started);
    CHECK(child_foreground && !can_activate(1)); // still suspended
    Message remove = (Message){.op = RemoveFolder, .n = 2, .data = {'d', 0}};
    object_request(0, &remove);
    CHECK(!remove.value && remove.error == 32);
    CHECK(signal->refs == 2 && page->refs == 2 && page->handles == 2 &&
          lookup(1, event.value)->sync == signal && lookup(1, section.value)->section == page);
    CHECK(!lookup(1, a.b) && !lookup(1, b.a) && tx->refs[1] == 4 && rx->refs[0] == 2);
    CHECK(lookup(1, in)->pipe == rx && lookup(1, out)->pipe == tx && lookup(1, err)->pipe == tx);
    CHECK(object(CloseObject, in, 0, 0).value && object(CloseObject, out, 0, 0).value &&
          object(CloseObject, err, 0, 0).value && rx->refs[0] == 1 && tx->refs[1] == 2);
    u32 process = m.a, thread = m.b;
    check_token_boundary(process);
    CHECK(m.c == guest_pid(1) && m.value == guest_tid(m.c, 0));
    m = launch();
    CHECK(process_request(0, &m) == 5);
    m = (Message){.op = ProcessInfo, .value = thread, .a = QueryProcessHandles};
    CHECK(process_request(0, &m) == 6 && !m.value);
    m = (Message){.op = ProcessInfo, .value = process, .a = QueryProcessHandles};
    CHECK(process_request(1, &m) == 6 && !m.value);
    m = (Message){.op = ProcessInfo, .value = process, .a = QueryProcessHandles};
    CHECK(!process_request(0, &m) && m.b == 5);
    m = (Message){.op = ProcessInfo, .value = ~0ul, .a = QueryProcessHandles};
    CHECK(!process_request(1, &m) && m.b == 5);
    m = (Message){.op = ProcessInfo, .value = ~0ul, .a = QueryProcessHandles, .n = 2};
    CHECK(process_request(1, &m) == 87 && !m.value);
    m = (Message){.op = ProcessInfo, .value = process, .a = QueryThreadExit};
    CHECK(process_request(0, &m) == 6);
    m = (Message){.op = ProcessInfo, .value = thread, .a = QueryThreadExit};
    CHECK(process_request(1, &m) == 6);
    m = (Message){.op = ProcessFinished, .a = 0xabcdef20};
    CHECK(process_request(1, &m) == 5);
    launched[1].started = 1;
    CHECK(can_activate(1));
    select_foreground(1);
    CHECK(!child_foreground && keyboard_owner == 2);
    select_foreground(0);
    CHECK(!can_activate(1));
    workspace = keyboard_owner = 0;
    m = (Message){.op = ProcessInfo, .value = process, .a = QueryProcessHandles};
    CHECK(process_request(0, &m) == 50 && !m.value);
    m = (Message){.op = CommandLine, .n = 10 + sizeof launch_info - 1};
    CHECK(process_request(1, &m) == 87 && !m.n && !m.value);
    m = (Message){.op = CommandLine, .n = 32};
    CHECK(process_request(0, &m) == 87);
    m = (Message){.op = CommandLine, .n = 32};
    CHECK(!process_request(1, &m) && m.n == 10 + sizeof launch_info &&
          m.value == (sizeof launch_info << 48 | 2ul << 32 | 4) &&
          decode(m.data + 10, 8) == 0x672c65e5 && decode(m.data + 18, 4) == 0x50006 &&
          decode(m.data + 8, 2) == 'D' && !decode(m.data + 4, 4) &&
          decode(m.data, 4) == 0x672c65e5);
    CHECK(m.a == in && m.b == out && m.c == err && m.inherit == 0x8003);
    m = (Message){.op = ProcessFinished, .a = 0xabcdef20};
    CHECK(process_request(0, &m) == 5);
    CHECK(!process_request(1, &m));
    CHECK(process_request(1, &m) == 5);
    m = (Message){.op = ProcessInfo, .value = process, .a = QueryProcessExit};
    CHECK(!process_request(0, &m) && m.b == 259);
    launched[1].primary = (Completion){.done = 1, .status = 27};
    child_disconnect(1, 0x20);
    m = (Message){.op = ProcessInfo, .value = process, .a = QueryProcessHandles};
    CHECK(!process_request(0, &m) && !m.b);
    m = (Message){.op = ProcessInfo, .value = process, .a = QueryProcessExit};
    CHECK(!process_request(0, &m) && m.b == 0xabcdef20);
    m = (Message){.op = ProcessInfo, .value = thread, .a = QueryThreadExit};
    CHECK(!process_request(0, &m) && m.b == 27);
    release_all(1);
    CHECK(signal->refs == 1 && page->refs == 1 && page->handles == 1);
    CHECK(!rx->refs[0] && !tx->refs[1] && rx->state == PipeClosing && tx->state == PipeClosing);
    release_all(0);
    CHECK(!store.anonymous[0].slots && !broker_handle_count(0));
    CHECK(!signal->refs && !page->refs && !page->handles);
    CHECK(!rx->state && !tx->state);
    CHECK(!lookup(0, thread) && !lookup(0, process));
    // Additional slots each have their own immutable launch snapshot.
    // A dormant or different peer cannot read it or report its exit.
    clients = 4;
    image_paths[2] = (GuestImage){.path = {'Y'}, .length = 1};
    image_paths[3] = (GuestImage){.path = {'Z'}, .length = 1};
    workspace = keyboard_owner = 1;
    m = launch();
    m.data[0] = 'z';
    m.data[2] = 0x33;
    CHECK(!process_request(0, &m) && m.c == guest_pid(3) && launched[3].created);
    u32 third = m.a, third_thread = m.b;
    snapshot_child();
    CHECK(child_foreground == 3 && !can_activate(1) && !can_activate(3));
    m = (Message){.op = CommandLine, .n = 32};
    CHECK(process_request(3, &m) == 87 && !m.n);
    m = (Message){.op = CommandLine, .n = 32};
    CHECK(process_request(2, &m) == 6 && !m.n);
    m = (Message){.op = ProcessFinished, .a = 33};
    CHECK(process_request(2, &m) == 6 && !launched[3].reported);
    m = launch();
    m.data[0] = 'y';
    m.data[2] = 0x22;
    CHECK(process_request(3, &m) == 5 && !launched[2].created);
    m = launch();
    m.data[0] = 'y';
    m.data[2] = 0x22;
    m.inherit = 2;
    CHECK(!process_request(0, &m) && m.c == guest_pid(2));
    u32 second = m.a;
    launched[2].started = launched[3].started = 1;
    CHECK(child_foreground == 2 && can_activate(2) && !can_activate(3));
    m = (Message){.op = ProcessInfo, .a = ResumePrimary, .value = third_thread};
    CHECK(process_request(2, &m) == 6);
    m = (Message){.op = CommandLine, .n = 32};
    CHECK(!process_request(3, &m) && m.n == 8 && m.data[0] == 0x33 && !m.inherit);
    m = (Message){.op = CommandLine, .n = 32};
    CHECK(!process_request(2, &m) && m.n == 8 && m.data[0] == 0x22 && m.inherit == 2);
    m = (Message){.op = ProcessFinished, .a = 0x33000055};
    CHECK(!process_request(3, &m) && !launched[2].reported);
    child_disconnect(3, 0x55);
    m = (Message){.op = ProcessInfo, .value = second, .a = QueryProcessExit};
    CHECK(!process_request(0, &m) && m.b == 259);
    m = (Message){.op = ProcessInfo, .value = third, .a = QueryProcessExit};
    CHECK(!process_request(0, &m) && m.b == 0x33000055);
    m = (Message){.op = ProcessFinished, .a = 0x22000055};
    CHECK(!process_request(2, &m));
    child_disconnect(2, 0x55);
    m = (Message){.op = ProcessInfo, .value = second, .a = QueryProcessExit};
    CHECK(!process_request(0, &m) && m.b == 0x22000055);
    release_all(0);
    quit(0);
}

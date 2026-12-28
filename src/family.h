#include "envblock.h"
#include "startwire.h"
// An application may start only explicitly approved peers selected by the operator.
// No guest-supplied path reaches a host filesystem or command interpreter.
enum {
    ErrorModeMask = 0x8003,
    ImageUnits = 260,
    CommandUnits = 512,
    QueryProcessId = 1,
    QueryThreadId,
    QueryThreadProcess,
    QueryProcessExit,
    QueryThreadExit,
    ResumePrimary,
    QueryProcessHandles
};
typedef struct {
    u16 path[ImageUnits];
    unsigned name, length;
} GuestImage;
#include "imagecount.h"
static GuestImage image_paths[Clients], library_paths[Clients][LibraryLimit];
static int child_mode;
typedef struct {
    Completion process, primary;
    unsigned created, started, reported, bytes;
    u32 standard[3], error_mode;
    unsigned environment_size, directory_size, startup_size;
    u8 command[2 * (CommandUnits + NameUnits) + EnvBytes + StartBytes];
} Child;
// One creation per pre-isolated worker. Only the broker changes these
// records. Slot zero is the parent and cannot be a launch target.
static Child launched[Clients];
static unsigned fold_path(unsigned c) {
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}
static int image_matches(const GuestImage *image, const u8 *path, unsigned bytes) {
    unsigned begin = bytes == 2 * image->length ? 0 : image->name;
    if (!bytes || !image->length || bytes != 2 * (image->length - begin))
        return 0;
    for (unsigned i = begin; i < image->length; i++)
        if (fold_path(image->path[i]) != fold_path(decode(path + 2 * (i - begin), 2)))
            return 0;
    return 1;
}
static unsigned child_image(const u8 *path, unsigned bytes) {
    for (unsigned slot = 1; slot < clients; ++slot)
        if (image_matches(image_paths + slot, path, bytes))
            return slot;
    return 0;
}
static void check_child_names(unsigned count) {
    // Compare exactly the spelling accepted for a short program name.
    // This also rejects two paths that differ only in the directory.
    for (unsigned i = 1; i < count; ++i) {
        const GuestImage *image = image_paths + i;
        const u8 *name = (const u8 *)(image->path + image->name);
        for (unsigned j = 0; j < i; ++j)
            if (image_matches(image_paths + j, name, 2 * (image->length - image->name)))
                fail("ambiguous deferred program name", i + 1);
    }
}
static void start_child(unsigned slot) {
    if (!channels[slot].pid || !exact(Write, channels[slot].reply[1], "!", 1))
        fail("child start", slot);
    launched[slot].started = 1;
}
static u32 completion_handle(Completion *object, unsigned index) {
    handles[0][index] = (Handle){.completion = object, .rights = CanWait};
    return issue_handle(0, index);
}
static u32 launch_child(unsigned owner, Message *m, unsigned bytes, u64 lengths) {
    if (!child_mode || owner || (clients == 2 && launched[1].created))
        return 5;
    if (bytes > FileBytes || (m->c & 3) == 2 || m->c > 7 || (m->inherit & ~ErrorModeMask))
        return 87;
    u32 redirect[3] = {0};
    if (m->c & 2) {
        if (bytes < 24)
            return 87;
        bytes -= 24;
        for (unsigned i = 0; i < 3; i++) {
            u64 number = decode(m->data + bytes + 8 * i, 8);
            Handle *h = lookup(0, number);
            if (!h || (!h->pipe && !h->file) || !shareable_handle(h))
                return 6;
            if (!(h->flags & Inheritable) || !(h->rights & (i ? 2 : 1)))
                return 5;
            redirect[i] = number;
        }
    }
    unsigned startup = 0;
    if (m->c & StartExtra) {
        startup = start_bytes(m->data, bytes);
        if (!startup)
            return 87;
        bytes -= startup;
    }
    unsigned dir_bytes = lengths >> 32, variables = lengths;
    Name directory = {0};
    if (dir_bytes > bytes ||
        (dir_bytes && !disk_name(&directory, m->data + bytes - dir_bytes, dir_bytes, 0)))
        return 87;
    bytes -= dir_bytes;
    if (variables > bytes || !valid_environment(m->data + bytes - variables, variables))
        return 87;
    bytes -= (unsigned)variables;
    if ((m->b & ~4u) || m->a >= bytes || (m->a | bytes) & 1 || bytes - m->a >= 2 * CommandUnits)
        return 87;
    unsigned slot = child_image(m->data, m->a);
    if (!slot)
        return 2;
    Child *child = launched + slot;
    if (child->created)
        return 5;
    if (opens[slot])
        return 87;
    for (unsigned i = m->a; i < bytes; i += 2)
        if (!decode(m->data + i, 2))
            return 87;
    if (!disk_directory(&directory))
        return 267;
    unsigned process = free_slot(0, OpenCount), thread = free_slot(0, process);
    if (process == OpenCount || thread == OpenCount)
        return 4;
    if (m->c & 1)
        for (unsigned i = 0; i < opens[0]; i++) {
            Handle *h = lookup(0, handle_number(0, i));
            if (h && (h->flags & Inheritable) && !shareable_handle(h))
                return 50;
        }
    if (approved[slot].reference) {
        u32 status = pin_image(slot);
        if (status)
            return status;
    }
    child->created = 1;
    // A launch can grant only this worker the next initial activation.
    child_foreground = workspace && keyboard_owner == 1 && !no_foreground ? slot : 0;
    working[slot] = directory;
    child->directory_size = dir_bytes;
    child->startup_size = startup;
    child->error_mode = m->inherit;
    if (m->c & 1) {
        // Numeric handles are stable in the child. No OS descriptors cross
        // this boundary. Validation is complete before the first copy.
        for (unsigned i = 0; i < opens[0]; i++) {
            Handle *h = lookup(0, handle_number(0, i));
            if (h && (h->flags & Inheritable)) {
                share_handle(&handles[slot][i], h, h->flags);
                handle_tags[slot][i] = handle_tags[0][i];
                opens[slot] = i + 1;
            }
        }
    }
    memcpy(child->standard, redirect, sizeof redirect);
    child->bytes = bytes - m->a;
    child->environment_size = variables;
    memcpy(child->command, m->data + m->a, child->bytes + variables + dir_bytes + startup);
    unsigned suspended = m->b;
    m->a = completion_handle(&child->process, process);
    m->b = completion_handle(&child->primary, thread);
    m->c = guest_pid(slot);
    m->value = guest_tid(m->c, 0);
    if (!suspended)
        start_child(slot);
    return 0;
}
static unsigned broker_handle_count(unsigned owner) {
    unsigned total = pipe_store && pipe_store->anonymous[owner].slots;
    for (unsigned i = 0; i < opens[owner]; ++i)
        total += handle_live(&handles[owner][i]);
    if (registry)
        for (unsigned i = 0; i < registry->count[owner]; ++i)
            total += registry->opened[owner][i].key != 0;
    return total;
}
static u32 process_request(unsigned owner, Message *m) {
    unsigned bytes = m->n;
    u64 handle = m->value;
    m->n = m->value = 0;
    if (m->op == Launch)
        return launch_child(owner, m, bytes, handle);
    if (m->op == ProcessInfo && m->a == QueryProcessHandles && handle == ~0ul) {
        if (owner >= Clients || bytes)
            return 87;
        m->b = broker_handle_count(owner);
        m->value = 1;
        return 0;
    }
    if (!child_mode || owner >= clients || (owner && !launched[owner].created))
        return 6;
    Child *child = launched + owner;
    if (m->op == CommandLine) {
        unsigned total =
            child->bytes + child->environment_size + child->directory_size + child->startup_size;
        if (!owner || !child->started || bytes < total)
            return 87;
        m->n = total;
        m->a = child->standard[0];
        m->b = child->standard[1];
        m->c = child->standard[2];
        m->inherit = child->error_mode;
        memcpy(m->data, child->command, m->n);
        m->value = child->bytes | (u64)child->directory_size << 32 | (u64)child->startup_size << 48;
        return 0;
    }
    if (bytes)
        return 87;
    if (m->op == ProcessFinished) {
        if (!owner || !child->started || child->reported)
            return 5;
        child->process.status = m->a;
        child->reported = 1;
        m->value = 1;
        return 0;
    }
    if (owner || m->op != ProcessInfo)
        return 6;
    Handle *h = lookup(0, handle);
    int process = m->a == QueryProcessId || m->a == QueryProcessExit || m->a == QueryProcessHandles;
    if (!h || !h->completion)
        return 6;
    // Match the actual completion object, including the process/thread
    // distinction. A guest-provided PID never selects a worker here.
    unsigned slot;
    for (slot = 1; slot < clients; ++slot) {
        child = launched + slot;
        if (child->created && h->completion == (process ? &child->process : &child->primary))
            break;
    }
    if (slot == clients)
        return 6;
    switch (m->a) {
    case QueryProcessId:
        m->b = guest_pid(slot);
        m->c = child->process.done;
        break;
    case QueryThreadProcess:
        m->b = guest_pid(slot);
        break;
    case QueryThreadId:
        m->b = guest_tid(guest_pid(slot), 0);
        break;
    case QueryProcessHandles:
        // After resume the active child may have additional private
        // thread and search handles. Do not report a partial count.
        if (child->process.done)
            m->b = 0;
        else if (child->started)
            return 50;
        else
            m->b = broker_handle_count(slot) + (child->standard[0] ? 0 : 3);
        break;
    case QueryProcessExit:
    case QueryThreadExit:
        m->b = h->completion->done ? h->completion->status : 259;
        break;
    case ResumePrimary:
        m->b = !child->started;
        if (!child->started)
            start_child(slot);
        break;
    default:
        return 87;
    }
    m->value = 1;
    return 0;
}
static void child_disconnect(unsigned owner, int code) {
    if (!child_mode)
        return;
    if (!owner) {
        for (unsigned slot = 1; slot < clients; ++slot)
            if (!launched[slot].started && !exact(Write, channels[slot].reply[1], "-", 1))
                fail("cancel unused child", slot);
        return;
    }
    Child *child = launched + owner;
    if (child->started) {
        if (!child->reported || (child->process.status & 255) != (unsigned)code)
            fail("abnormal child exit", code);
        child->process.done = 1;
        if (!child->primary.done)
            child->primary = child->process;
    }
}

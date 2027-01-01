// The deferred worker stays behind its start barrier until the
// designated job is present in the private, complete archive. Verify every
// byte delivered against the operator digest, including the omitted code.
// Never authorize using the MSI, ProductCode or archive checksum alone.
static Sha256 program_hash;
static unsigned program_cursor;
static u32 program_status;
static int program_permitted(unsigned op) {
    if (op == Diagnostic)
        return 1;
    if (program_phase == ProgramLoading)
        return op == (service_cache.data ? ReadImageFrame : ReadImage);
    if (program_phase != ProgramRunning)
        return 0;
    return op == ReadCodePage || op == NextProgramSlice || op == ProcessFinished || op == Output || op == ErrorOutput ||
           op == Timestamp || op == FileTimeNow || op == PublishThread || op == RetireThread;
}
static int valid_program_source(void) {
    const MemoryFile *file = &program_candidate;
    return deferred.slot && deferred.slot < clients && channels[deferred.slot].pid &&
           assigned_package[0] && installer_owner(1, prepared.a) && prepared.value == staged &&
           staged <= archive_capacity && code_copy && file->archive && file->length == deferred.bytes &&
           deferred.bytes > LargeExeLimit && deferred.bytes <= PagedExeLimit &&
           same_name(&file->name, &deferred.file) && file->archive - 1 <= staged &&
           file->length <= staged - (file->archive - 1);
}
static int launch_program(unsigned owner, Message *m) {
    if (owner != 1 || m->op != RunInstallProgram || m->n || m->b != deferred.kind ||
        m->c || m->value || !m->a || m->a != prepared.a || program_phase != ProgramIdle ||
        !valid_program_source() || monotonic() >= scm.deadline)
        return 0;
    if (service_cache.data && (!valid_candidate() ||
        !compared_service(&staged_service, &install_candidate) || !lend_code_window()))
        return 0;
    program_phase = ProgramLoading;
    if (!service_cache.data)
        sha256_begin(&program_hash);
    code_source.owner = deferred.slot;
    channels[deferred.slot].created_at = utc_filetime();
    if (!exact(Write, channels[deferred.slot].reply[1], "!", 1))
        fail("deferred program barrier", deferred.slot);
    return 1;
}
// One private reply header publishes one checked, read-only delivery
// frame. No guest controls the address, row count or verifier cursor.
static void read_program_frame(unsigned owner, Message *m) {
    unsigned pos = program_cursor;
    int empty = !m->a && !m->c && !m->n && !m->value;
    m->n = m->value = m->c = 0;
    m->error = 5;
    if (!empty || m->b != pos || owner >= clients || !program_worker(owner) ||
        m->op != ReadImageFrame || program_phase != ProgramLoading || !service_cache.data ||
        !service_cache.sealed || !service_cache.borrowed || !delivery[owner] ||
        delivery_size[owner] != ArchiveChunk || !valid_program_source() || pos >= deferred.bytes)
        return;
    unsigned n = review_packet(program_candidate.archive, deferred.bytes, pos);
    if (!n || n > ArchiveChunk || !review_program(pos, delivery[owner], n)) {
        program_phase = ProgramRejected;
        m->error = 193;
        return;
    }
    // The helper can only reuse this private window after the next
    // request. Do not read code back from a worker-facing mapping.
    collect_code(pos, service_cache.window, n);
    program_cursor += n;
    if (program_cursor == deferred.bytes) {
        code_source.data = code_copy;
        program_phase = ProgramRunning;
    }
    m->error = 0;
    m->value = deferred.bytes;
    m->c = n;
    __atomic_thread_fence(__ATOMIC_RELEASE);
}
static void read_program(Message *m) {
    unsigned capacity = m->n, pos = program_cursor;
    m->n = m->value = 0;
    m->error = 5;
    if (service_cache.data || program_phase != ProgramLoading || capacity != VolumeBytes ||
        m->b != pos || m->a || m->c || !valid_program_source() || pos >= deferred.bytes)
        return;
    unsigned room = ArchivePage - (program_candidate.archive - 1 + pos) % ArchivePage;
    unsigned n = deferred.bytes - pos;
    if (n > room)
        n = room;
    if (n > capacity)
        n = capacity;
    m->error = read_staged_image(&program_candidate, pos, transfer_bytes, n);
    if (m->error)
        return;
    sha256_feed(&program_hash, transfer_bytes, n);
    collect_code(pos, transfer_bytes, n);
    program_cursor += n;
    if (program_cursor == deferred.bytes) {
        u8 digest[32];
        sha256_end(&program_hash, digest);
        if (!same_digest(digest, deferred.digest)) {
            program_phase = ProgramRejected;
            m->error = 193;
            return;
        }
        code_source.data = code_copy;
        program_phase = ProgramRunning;
    }
    m->n = n;
    m->value = deferred.bytes;
}
static void program_disconnect(unsigned slot, int *result) {
    Channel *caller = &channels[1];
    Message *m = &caller->pending;
    if (program_phase == ProgramUnused)
        return;
    if (!program_worker(slot) || m->op != RunInstallProgram || !installer_owner(1, m->a))
        fail("unexpected deferred program exit", slot);
    // Type 34 + 0x40 ignores a normal nonzero application status only.
    // Loader faults, interpreter errors and missing reports still abort.
    int completed = program_phase == ProgramReported && !worker_failed &&
                    (program_status & 255) == (unsigned)*result;
    int ok = completed && (!program_status || (deferred.kind & 64));
    code_source.data = 0;
    if (ok && service_cache.data)
        ok = restore_code_window();
    program_phase = ok ? ProgramComplete : ProgramRejected;
    if (completed)
        *result = 0;
    m->value = ok ? 0 : 1603;
    m->n = 0;
    respond(caller);
}
static void cancel_program(void) {
    if (deferred.slot && program_phase == ProgramIdle) {
        program_phase = ProgramUnused;
        if (!exact(Write, channels[deferred.slot].reply[1], "-", 1))
            fail("unused deferred program barrier", deferred.slot);
    }
}

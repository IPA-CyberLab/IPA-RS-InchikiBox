// Only the optional third process can execute the dependent service,
// from a pending transaction or a fully checked installed image.
// A pending service never gets access to the other ports of the host
// that is installing it. A separately booted one may issue local queries.
enum { JobReady, JobStarting, JobRunning, JobStopping, JobCancelled, JobDone };
static unsigned job_phase;
static int job_network_allowed(unsigned owner) {
    return boot_network && !start_installed && owner == 2 && clients == 3 &&
           approved[2].consumed && job_phase >= JobStarting && job_phase <= JobStopping &&
           installing.status[1] != ServiceStopped &&
           installing.connected && installing.registered && net_host.phase == NetServing;
}
// The stored service may operate on its own server handles only.
// Do not let generic ReadDisk/WriteDisk fall through to the filesystem.
static int server_pipe_handle(u64 value) {
    Handle *h = lookup(2, value);
    return h && h->pipe && !h->side && authorized_pipe_name(&h->pipe->name);
}
static int job_pipe_request(Message *m) {
    if (!service_pipe.ch[0] || !job_network_allowed(2))
        return 0;
    if (m->op == NewPipe) {
        Name name = {0};
        if (!pipe_name(m, &name, 4) || !authorized_pipe_name(&name) || m->inherit) {
            pipe_failure(m, 5);
            return 1;
        }
        return pipe_request(2, m);
    }
    if ((m->op >= CreatePort && m->op <= SetPortModes) ||
        (m->op >= QueuePipeRead && m->op <= QueuePipeConnect) ||
        m->op == CancelRequests || m->op == CollectRequest || m->op == PollRequests) {
        // Validate the endpoint even for operations whose common handler
        // also accepts files, directory notifications or Winsock handles.
        if ((m->op == CreatePort && m->port_file && !server_pipe_handle(m->port_file)) ||
            ((m->op == SetPortModes || m->op == CancelRequests ||
              (m->op >= QueuePipeRead && m->op <= QueuePipeConnect)) &&
             !server_pipe_handle(m->value))) {
            pipe_failure(m, 6);
            return 1;
        }
        object_request(2, m);
        return 1;
    }
    if (m->op != ListenPipe && m->op != DisconnectPipe && m->op != PipeInfo &&
        m->op != PipeMode && m->op != PipePeek && m->op != PipeState &&
        m->op != PipePeer && m->op != ReadDisk && m->op != WriteDisk &&
        m->op != FlushDisk && m->op != TypeDisk)
        return 0;
    if (!server_pipe_handle(m->value)) {
        pipe_failure(m, 6);
        return 1;
    }
    return pipe_request(2, m);
}
static u32 read_staged_image(const MemoryFile *f, unsigned pos, u8 *p, unsigned n) {
    return archive_read_range(f, pos, p, n, staged);
}
static int valid_candidate(void) {
    const Approval *a = &approved[2];
    const MemoryFile *f = &install_candidate;
    return start_installed && a->reference && f->archive && f->length && f->length == a->bytes &&
           f->length <= LargeExeLimit && same_name(&f->name, &a->name) && prepared.a &&
           prepared.value == staged && staged <= archive_capacity;
}
static u32 install_image(void) {
    if (!valid_candidate())
        return 193;
    return match_image(&approved[2], &install_candidate, read_staged_image);
}
static void install_read(Message *m) {
    Approval *a = &approved[2];
    unsigned capacity = m->n;
    m->n = m->value = 0;
    if (service_cache.data || job_phase != JobStarting || a->consumed || m->a ||
        m->b != a->cursor || capacity != image_offer(a->bytes, a->cursor)) {
        m->error = 5;
        return;
    }
    if (!valid_candidate()) {
        m->error = 193;
        return;
    }
    deliver_archive(a, &install_candidate, read_staged_image, capacity, m);
}
// Only the pinned service may read the restored, sealed cache. Retain
// each row comparison, publish the cursor once per checked group, and
// still verify the entire archive at install_finish before publication.
static void read_service_frame(unsigned owner, Message *m) {
    Approval *a = approved + 2;
    unsigned pos = a->cursor;
    int empty = !m->a && !m->c && !m->n && !m->value;
    m->n = m->value = m->c = 0;
    m->error = 5;
    if (!empty || m->b != pos || owner >= clients || !job_worker(owner) ||
        m->op != ReadImageFrame || job_phase != JobStarting || a->consumed || !delivery[owner] ||
        delivery_size[owner] != ArchiveChunk || !service_cache.data || !service_cache.sealed ||
        !captured_service() || verifier.step != ReviewFinal || verifier.failed ||
        !valid_candidate() || pos >= a->bytes)
        return;
    unsigned bytes = review_packet(install_candidate.archive, a->bytes, pos);
    if (!bytes || bytes > ArchiveChunk)
        return;
    for (unsigned i = 0; i < bytes;) {
        unsigned n;
        m->error = match_image_part(a, &install_candidate, cache_read, pos + i, &n);
        if (m->error || !n || n > bytes - i) {
            if (!m->error)
                m->error = 193;
            return;
        }
        memcpy(delivery[owner] + i, transfer_bytes, n);
        i += n;
    }
    a->cursor += bytes;
    a->consumed = a->cursor == a->bytes;
    m->c = bytes;
    m->value = a->bytes;
    __atomic_thread_fence(__ATOMIC_RELEASE);
}
static int install_request_allowed(unsigned op) {
    if (op == Diagnostic)
        return 1;
    if (op == ReadImageFrame)
        return service_cache.data && start_installed && job_phase == JobStarting;
    if (op == ReadImage)
        return !service_cache.data && (!boot_network || job_phase == JobStarting);
    if (!approved[2].consumed || job_phase < JobStarting || job_phase > JobStopping)
        return 0;
    if (op == ResolveDns || op == NetworkQuery)
        return job_network_allowed(2);
    return op == Output || op == ErrorOutput || op == Timestamp || op == FileTimeNow ||
           op == WaitBatch || op == CloseObject || (op >= OpenEvent && op <= CancelObjectWait) ||
           (op >= ScName && op <= ScAcknowledge);
}
static void release_job(void) {
    job_phase = JobStarting;
    installing.released = 1;
    installing.status[0] = ServiceOwn;
    installing.status[1] = ServiceStarting;
    installing.status[6] = 2000;
    scm.deadline = monotonic() + 30000000000ul;
    if (!exact(Write, channels[2].reply[1], "!", 1))
        fail("dependent service startup", 2);
}
static u32 install_begin(void) {
    if (!start_installed || job_phase != JobReady || service_clients() != install_participants() ||
        (split_network && (!install_catalog || !peer_parked())) || !channels[2].pid ||
        !installer_owner(1, prepared.a) || approved[2].consumed)
        return 5;
    // Recheck the complete create-only manifest before allowing any
    // service instructions to execute. No record has been committed yet.
    ScArgView args = {0};
    u32 status = validate_start_volume(&prepared, 0, &args);
    if (!status && approved[2].bytes > FullExeLimit) {
        if ((service_cache.data && (!service_cache.sealed || verifier.step != ReviewFinal)) ||
            !valid_candidate() || !compared_service(&staged_service, &install_candidate))
            status = 193;
    } else if (!status) {
        status = install_image();
    }
    if (status)
        return status;
    installed_args = args;
    release_job();
    return 0;
}
static void install_finish(u32 status) {
    Channel *host = channels + 1;
    Message *m = &host->pending;
    if (m->op != CommitArchive || !installer_owner(1, m->a) || m->a != prepared.a ||
        job_phase != JobStarting)
        fail("installer service completion", job_phase);
    if (!status) {
        if (monotonic() >= scm.deadline || !approved[2].consumed ||
            (service_cache.data ? !review_final() : !!install_image()))
            fail("installer service validation", 2);
        disk_now = utc_filetime();
        status = publish_archive();
        if (status)
            fail("installer service publication", status);
        installing.installed = 1;
        job_phase = JobRunning;
    } else {
        clear_archive();
        scm.deadline = monotonic() + 5000000000ul;
        job_phase = JobDone;
    }
    m->value = status;
    m->n = 0;
    respond(host);
}
static void install_progress(void) {
    if (boot_network && job_phase == JobReady && net_host.phase == NetServing) {
        // The volume and reference were compared before any service ran.
        // Check actual prerequisites only after the shared workers started.
        unsigned err = sc_requirements(&saved_service);
        if (err)
            fail("service dependency at boot", err);
        release_job();
        return;
    }
    if (job_phase == JobStarting && installing.status[1] == ServiceRunning) {
        if (!installing.connected || !installing.registered || !(installing.status[2] & 1) ||
            installing.status[3] || installing.status[4])
            fail("installer service did not accept stop", installing.status[2]);
        if (boot_network) {
            if (!approved[2].consumed || net_host.phase != NetServing ||
                monotonic() >= scm.deadline || sc_requirements(&saved_service))
                fail("network service boot incomplete", 2);
            installing.installed = 1;
            job_phase = JobRunning;
            scm.deadline = 0;
            if (!exact(Write, channels[0].reply[1], "!", 1))
                fail("network service client startup", 0);
        } else
            install_finish(0);
    } else if (job_phase == JobRunning && installing.status[1] != ServiceRunning)
        fail("installed service stopped before client", installing.status[1]);
}
static void install_disconnect(unsigned owner) {
    if (owner == 2) {
        if (job_phase == JobStarting) {
            if (boot_network)
                fail("network service could not start", installing.status[1]);
            install_finish(1603);
            return;
        }
        if (job_phase == JobCancelled) {
            job_phase = JobDone;
            return;
        }
        if (job_phase != JobStopping || installing.status[1] != ServiceStopped ||
            installing.status[3] || installing.status[4] || installing.control || installing.issued)
            fail("incomplete installer service shutdown", job_phase);
        job_phase = JobDone;
    } else if (job_phase == JobReady) {
        job_phase = JobCancelled;
        if (!exact(Write, channels[2].reply[1], "-", 1))
            fail("cancel installer service", 2);
    } else if (job_phase == JobRunning) {
        // The client can exit while the installed service is awaiting a
        // synchronous local reply. Its request keeps the shorter deadline.
        if (net_host.queued || (net_host.active && net_host.requester != 2) ||
            net_host.phase != NetServing ||
            installing.status[1] != ServiceRunning)
            fail("installer exited with active work", job_phase);
        job_phase = JobStopping;
        installing.control = 1;
        u64 limit = monotonic() + 10000000000ul;
        if (net_host.active) {
            net_host.outer_deadline = limit;
            if (scm.deadline > limit)
                scm.deadline = limit;
        } else
            scm.deadline = limit;
        return;
    } else if (job_phase != JobDone)
        fail("installer client disconnected", job_phase);
    // The shared service group must outlive the dependent service.
    net_host_disconnect(0);
}

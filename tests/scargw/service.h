typedef struct {
    H handle, event;
    Status status;
} Worker;
static Worker jobs[2];
static D control(D op, D kind, H data, H context) {
    Worker *job = context;
    CHECK(op == 1 && !kind && !data && job->status.state == 4, 40);
    job->status.state = 3;
    job->status.accepted = 0;
    job->status.hint = 1000;
    job->status.checkpoint = 1;
    CHECK(SetServiceStatus(job->handle, &job->status) && SetEvent(job->event), 41);
    return 0;
}
static void await_stop(Worker *job, D type, char marker) {
    job->event = CreateEventW(0, 1, 0, 0);
    CHECK(job->handle && job->event, 42);
    job->status.type = type;
    job->status.state = 4;
    job->status.accepted = 1;
    mark(marker);
    CHECK(SetServiceStatus(job->handle, &job->status), 43);
    CHECK(!WaitForSingleObject(job->event, 5000) && CloseHandle(job->event), 44);
    job->status.state = 1;
    job->status.checkpoint = job->status.hint = 0;
    mark(marker + 32);
    CHECK(SetServiceStatus(job->handle, &job->status), 45);
}

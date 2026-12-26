// All monotonic clocks within this virtual session use a common epoch.
static u64 uptime_ns(void) {
    Message now = {.op = Timestamp};
    return rpc(&now) - session_start;
}
static u64 clock_api(unsigned id, u64 destination) {
    if (id == ApiGetTickCount || id == ApiGetTickCount64) {
        u64 elapsed = uptime_ns() / 1000000;
        return id == ApiGetTickCount ? (u32)elapsed : elapsed;
    }
    if (id == ApiQueryPerformanceCounter || id == ApiQueryPerformanceFrequency) {
        save(destination, 8, id == ApiQueryPerformanceFrequency ? 10000000 : uptime_ns() / 100);
        return 1;
    }
    if (id == ApiGetSystemTimeAsFileTime || id == ApiGetSystemTimePreciseAsFileTime) {
        Message utc = {.op = FileTimeNow};
        save(destination, 8, rpc(&utc));
        return 0;
    }
    fail("clock API", id);
}

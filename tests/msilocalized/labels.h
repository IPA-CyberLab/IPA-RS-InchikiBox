// Verify a private, installed service through both A and W on each ABI.
API int QueryServiceConfigA(H, Config *, D, D *);
API int QueryServiceConfig2A(H, D, void *, D, D *);
API int GetServiceDisplayNameA(H, const char *, char *, D *);
API int GetServiceDisplayNameW(H, const W *, W *, D *);
API int GetServiceKeyNameA(H, const char *, char *, D *);
API int GetServiceKeyNameW(H, const W *, W *, D *);
static const W display[] = L"日本 Offline";
static const W desc[] = L"日本 v1.2.3 (Offline)";
static const char ansi_name[] = "IBoxTest-F64A19D5";
static const char ansi_display[] = "\x93\xfa\x96\x7b Offline";
static const char ansi_desc[] = "\x93\xfa\x96\x7b v1.2.3 (Offline)";
static int same_bytes(const void *raw, const char *expected) {
    if (!raw)
        return 0;
    const char *p = raw;
    while (*expected && *expected == *p) {
        expected++;
        p++;
    }
    return *expected == *p;
}
static void check_labels(H manager, H job) {
    char label[70];
    W name[70];
    D n = sizeof(ansi_display) - 1;
    label[0] = '!';
    CHECK(!GetServiceDisplayNameA(manager, ansi_name, label, &n) && GetLastError() == 122 &&
              n == sizeof(ansi_display) - 1 && label[0] == '!',
          41);
    n = sizeof(label);
    CHECK(GetServiceDisplayNameA(manager, ansi_name, label, &n) && n == sizeof(ansi_display) - 1 &&
              same_bytes(label, ansi_display),
          42);
    n = 70;
    CHECK(GetServiceDisplayNameW(manager, NAME, name, &n) && n == sizeof(display) / 2 - 1 &&
              equal(name, display),
          43);
    n = sizeof(label);
    CHECK(GetServiceKeyNameA(manager, ansi_display, label, &n) && n == sizeof(ansi_name) - 1 &&
              same_bytes(label, ansi_name),
          44);
    n = 70;
    CHECK(GetServiceKeyNameW(manager, display, name, &n) && n == sizeof(NAME) / 2 - 1 &&
              equal(name, NAME),
          45);
    D required;
    CHECK(!QueryServiceConfigA(job, 0, 0, &required) && GetLastError() == 122 &&
              required >= sizeof(Config) && required < sizeof(data),
          46);
    data.bytes[required] = 0x56;
    CHECK(QueryServiceConfigA(job, &data.config, required, &n) && data.bytes[required] == 0x56 &&
              same_bytes(data.config.display, ansi_display),
          47);
#ifdef SERVICE_COMMAND
    CHECK(same_bytes(data.config.path, SERVICE_LINE_A) &&
              same_bytes(data.config.user, "LocalSystem"),
          50);
#endif
    CHECK(!QueryServiceConfig2A(job, 1, 0, 0, &required) && GetLastError() == 122 &&
              required == 8 + sizeof(ansi_desc),
          48);
    data.bytes[required] = 0x51;
    CHECK(QueryServiceConfig2A(job, 1, &data, required, &n) && data.bytes[required] == 0x51 &&
              same_bytes(data.text, ansi_desc),
          49);
}

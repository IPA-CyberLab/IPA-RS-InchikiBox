// Deliberately unsorted. The conditionally referenced DLL is absent.
// No action in this test should be able to run native code.
static const Col Upgrade[] = {{"UpgradeCode", 0x2d26},   {"VersionMin", 0x3d14},
                              {"VersionMax", 0x3d14},    {"Language", 0x3dff},
                              {"Attributes", 0x2104},    {"Remove", 0x1dff},
                              {"ActionProperty", 0x0d48}};
static const char *const bounds[] = {
    "{79A232F3-EF29-4790-A677-D396FA26CF55}", 0, "1.5.0", "1041", "1", 0, "PREVIOUS"};
TABLE(Upgrade, bounds);
static const Col AppSearch[] = {{"Property", 0x2d48}, {"Signature_", 0x2d48}};
static const char *const probes[] = {"MAJOR", "Major", "BUILDID", "Build"};
TABLE(AppSearch, probes);
static const Col RegLocator[] = {
    {"Signature_", 0x2d48}, {"Root", 0x0502}, {"Key", 0x0dff}, {"Name", 0x1dff}, {"Type", 0x1502}};
#define OS_KEY "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion"
static const char *const lookups[] = {"Major", "2", OS_KEY, "CurrentMajorVersionNumber", "18",
                                      "Build", "2", OS_KEY, "CurrentBuildNumber",        "18"};
TABLE(RegLocator, lookups);
#undef OS_KEY
static const Col CustomAction[] = {{"Action", 0x2d48},
                                   {"Type", 0x0502},
                                   {"Source", 0x1d48},
                                   {"Target", 0x1dff},
                                   {"ExtendedType", 0x1104}};
static const char *const custom[] = {
    "Compose", "51",      "RESULT", "[SAVED]/[MAJOR]/[BUILDID]", 0,     "SaveInput", "307",
    "SAVED",   "[MAJOR]", 0,        "OnlyIfRequested",           "257", "Absent",    "NeverExecute",
    0};
TABLE(CustomAction, custom);
static const Col LaunchCondition[] = {{"Condition", 0x2dff}, {"Description", 0x0fff}};
static const char *const launch[] = {
    "NOT BLOCK AND VersionNT > 400 AND VersionNT64 AND BUILDID = \"26300\"", "Unexpected build"};
TABLE(LaunchCondition, launch);

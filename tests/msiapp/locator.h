// Distinct names keep the registry source and AppSearch property separate.
static const Col AppSearch[] = {{"Property", 0x2d48}, {"Signature_", 0x2d48}};
static const char *const probes[] = {"MAJOR",  "Major",    "BUILDID",  "Build",   "TITLE",
                                     "Name",   "COUNT",    "Signed",   "EXPAND",  "Variable",
                                     "BYTES",  "Bytes",    "FOLDER",   "FindDir", "MISSING",
                                     "NotSet", "INDIRECT", "Indirect", "EXTRA",   "Other"};
TABLE(AppSearch, probes);
static const Col RegLocator[] = {
    {"Signature_", 0x2d48}, {"Root", 0x0502}, {"Key", 0x0dff}, {"Name", 0x1dff}, {"Type", 0x1502}};
#define OS_KEY "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion"
#define USER_KEY "Software\\InchikiBox-Locator"
static const char *const locations[] = {"Major",
                                        "2",
                                        OS_KEY,
                                        "CurrentMajorVersionNumber",
                                        "18",
                                        "Build",
                                        "2",
                                        OS_KEY,
                                        "CurrentBuildNumber",
                                        "18",
                                        "Name",
                                        "1",
                                        USER_KEY,
                                        "Label",
                                        "18",
                                        "Signed",
                                        "1",
                                        USER_KEY,
                                        "Number",
                                        "2",
                                        "Variable",
                                        "1",
                                        USER_KEY,
                                        "Path",
                                        "2",
                                        "Bytes",
                                        "1",
                                        USER_KEY,
                                        "Raw",
                                        "18",
                                        "ParentDir",
                                        "1",
                                        USER_KEY,
                                        0,
                                        "16",
                                        "NotSet",
                                        "2",
                                        USER_KEY,
                                        "Label",
                                        "18",
                                        "Indirect",
                                        "1",
                                        USER_KEY,
                                        "[SELECTED]",
                                        "18",
                                        "Other",
                                        "1",
                                        USER_KEY,
                                        "Unsupported",
                                        "18"};
TABLE(RegLocator, locations);
static const Col DrLocator[] = {
    {"Signature_", 0x2d48}, {"Parent", 0x3d48}, {"Path", 0x3dff}, {"Depth", 0x1502}};
static const char *const parents[] = {"FindDir", "ParentDir", 0, 0};
TABLE(DrLocator, parents);
#undef OS_KEY
#undef USER_KEY

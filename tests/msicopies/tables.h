// Two destinations for one compressed member. A self-copy has no
// effect. The collision variant differs only in the last target name.
static const Col DuplicateFile[] = {{"FileKey", 0x2d48},
                                    {"Component_", 0x0d48},
                                    {"File_", 0x0d48},
                                    {"DestName", 0x1fff},
                                    {"DestFolder", 0x1d48}};
static const char *const duplicates[] = {
    "Same",   "Documents", "First",     0,
    "APPDIR", "Again",     "Documents", "First",
    0,        "MENU",
#ifdef DUPLICATE_CONFLICT
    "Alias",  "Documents", "First",     "SECOND.EXE|" APP_LONG_NAME,
    "MENU"
#else
    "Alias",  "Documents", "First",     "SECOND.EXE|Second copy.exe",
    "APPDIR"
#endif
};
TABLE(DuplicateFile, duplicates);

static const Col Binary[] = {{"Name", 0x2d48}, {"Data", 0x0900}};
static const char *const binaries[] = {
    "GuestActions", "1",
#ifdef MANY_OBJECTS
    "One", "1", "Two", "1", "Three", "1", "Four", "1", "Five", "1",
#endif
};
TABLE(Binary, binaries);
static const Col CustomAction[] = {{"Action", 0x2d48},
                                   {"Type", 0x0502},
                                   {"Source", 0x1d48},
                                   {"Target", 0x1dff},
                                   {"ExtendedType", 0x1104}};
static const char *const actions[] = {"ProbeMachine", "257", "GuestActions", "Machine", 0,
                                      "Carry",        "1",   "GuestActions", "Carry",   0,
                                      "CancelAction", "1",   "GuestActions", "Cancel",  0};
TABLE(CustomAction, actions);
static const Col LaunchCondition[] = {{"Condition", 0x2dff}, {"Description", 0x0fff}};
const char *const checks[] = {arm ? "PROBEDCPU = \"ARM64\" AND COPIED = \"Znitial\""
                                  : "PROBEDCPU = \"AMD64\" AND COPIED = \"Znitial\"",
                              "Action result is missing or wrong"};
TABLE(LaunchCondition, checks);

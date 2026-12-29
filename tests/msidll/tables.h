static const Col Binary[] = {{"Name", 0x2d48}, {"Data", 0x0900}};
static const char *const binaries[] = {
    "GuestActions", "1",
#ifdef PAIR_DLL
    "Quality",      "1",
#endif
#ifdef MANY_OBJECTS
    "One",          "1", "Two", "1", "Three", "1", "Four", "1", "Five", "1",
#endif
};
TABLE(Binary, binaries);
#ifndef DUAL_EXE
static const Col CustomAction[] = {{"Action", 0x2d48},
                                   {"Type", 0x0502},
                                   {"Source", 0x1d48},
                                   {"Target", 0x1dff},
                                   {"ExtendedType", 0x1104}};
static const char *const actions[] = {
#ifdef SCHEDULE_TEST
    "SetScheduled", "51", "RunScheduled", "[ProductLanguage]/[TESTMODE]", 0,
    "RunScheduled", "3073", "Quality", "Scheduled", 0,
    "BadScheduled", "3073", "Quality", "Unknown", 0,
    "AgainScheduled", "3073", "Quality", "Scheduled", 0,
    "ChangeScheduled", "51", "RunScheduled", "changed", 0,
#endif
#if defined(SERVICE_CHECK)
    "CheckServices", "257", "Quality", "Check", 0,
#elif defined(PAIR_DLL)
    "VerifyStart",  "257", "Quality",      "Validate", 0,
    "VerifyEnd",    "1",   "Quality",      "Finish",   0,
#endif
    "ProbeMachine", "257", "GuestActions", "Machine",  0,
    "Carry",        "1",   "GuestActions", "Carry",    0,
    "CancelAction", "1",   "GuestActions", "Cancel",   0};
TABLE(CustomAction, actions);
#endif
static const Col LaunchCondition[] = {{"Condition", 0x2dff}, {"Description", 0x0fff}};
#if defined(ASSIGNMENT_TEST)
const char *const checks[] = {"ALLREADY = \"1\"", "Services are missing",
                              "Privileged", "Package is not assigned",
                              "ASSIGNED = \"1\"", "Action did not observe assignment"};
#elif defined(SERVICE_CHECK)
const char *const checks[] = {arm ? "PROBEDCPU = \"ARM64\" AND ALLREADY = \"1\""
                                  : "PROBEDCPU = \"AMD64\" AND ALLREADY = \"1\"",
                              "Service requirements are not met"};
#elif defined(PAIR_DLL)
const char *const checks[] = {arm ? "PROBEDCPU = \"ARM64\" AND VERIFIED = \"Y\""
                                  : "PROBEDCPU = \"AMD64\" AND VERIFIED = \"Y\"",
                              "Second action result is missing or wrong"};
#else
const char *const checks[] = {arm ? "PROBEDCPU = \"ARM64\" AND COPIED = \"Znitial\""
                                  : "PROBEDCPU = \"AMD64\" AND COPIED = \"Znitial\"",
                              "Action result is missing or wrong"};
#endif
TABLE(LaunchCondition, checks);

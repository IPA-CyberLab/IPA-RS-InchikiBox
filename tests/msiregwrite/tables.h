// Three independent key paths. Include an unselected protected branch
// to check that the action visits only components costed for installation.
static const Col Registry[] = {
    {"Registry", 0x2d48}, {"Root", 0x0502}, {"Key", 0x0fff},
    {"Name", 0x1fff}, {"Value", 0x1f00}, {"Component_", 0x0d48}};
static const char *const values[] = {
    "UserValue", "1", "Software\\IBProbe", "Item", "#487", "User",
    "MachinePath", "2", "Software\\IBProbe", "Item", "[HELD]", "Launch",
    "Default", "0", "IBTest", 0, "Test class", "Launch",
    "Blank", "0", "IBTest", "URL Protocol", 0, "Launch",
    "Cmd", "0", "IBTest\\shell\\open\\command", 0, "\"[#First]\" \"%1\"", "Launch",
    "EmptyKey", "0", "IBEmpty", "+", 0, "Empty",
    "Uninstall", "2", "Software\\OldProbe", "-", 0, "Documents",
    "Expand", "2", "Software\\IBProbe", "Here", "#%%APPDATA%", "Launch",
    "Literal", "2", "Software\\IBProbe", "Hash", "##word", "Launch",
    "Binary", "2", "Software\\IBProbe", "Code", "#x017fFA00", "Launch",
#ifdef SCOPED_TREE
    "Story", "2", "Software\\IBProbe", "Description",
    "A long record verifies that directory keys, the icon, shortcuts and file rights "
    "can accompany an entire set of registry writes without changing the size of an "
    "ordinary guest file operation. All names and descriptions in this test are synthetic.",
    "Launch",
#endif
    "NotSelected", "2", "Software\\Microsoft", "Unselected", "#9", "Dormant"};
TABLE(Registry, values);

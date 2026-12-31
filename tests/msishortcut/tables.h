// One icon and two non-advertised links. One property is set after
// CostFinalize. The other target is a direct file-key reference.
#ifdef BADGE_IMAGE
#define BADGE_KEY "Badge.exe"
#else
#define BADGE_KEY "Badge"
#endif
static const Col Icon[] = {{"Name", 0x2d48}, {"Data", 0x0900}};
static const char *const artwork[] = {BADGE_KEY, "1"};
TABLE(Icon, artwork);
static const Col Shortcut[] = {
    {"Shortcut", 0x2d48}, {"Directory_", 0x0d48}, {"Name", 0x0fff},
    {"Component_", 0x0d48}, {"Target", 0x0d48}, {"Arguments", 0x1dff},
    {"Description", 0x1fff}, {"Hotkey", 0x1502}, {"Icon_", 0x1d48},
    {"IconIndex", 0x1502}, {"ShowCmd", 0x1502}, {"WkDir", 0x1d48},
    {"DisplayResourceDLL", 0x1dff}, {"DisplayResourceId", 0x1502},
    {"DescriptionResourceDLL", 0x1dff}, {"DescriptionResourceId", 0x1502}};
static const char *const shortcuts[] = {
#ifdef SERVICE_CLIENT
    "Link1", "MENU", "LAUNCH|Launch utility", "Monitor", "[#Second]", "IBoxTest-F64A19D5",
    "Guest utility", 0, BADGE_KEY, 0, 0, "APPDIR", 0, 0, 0, 0,
    "Link2", "AUTORUN", "Startup", "Monitor", "[#Second]", "IBoxTest-F64A19D5",
#else
#ifdef NOTE_APPLICATION
    "Link1", "MENU", "NOTES|" PRODUCT_NAME, "Documents", "[HELD]", 0,
    // 文章を入力して保存 in the package code page.
    "\x95\xb6\x8f\xcd\x82\xf0\x93\xfc\x97\xcd\x82\xb5\x82\xc4\x95\xdb\x91\xb6",
    0, BADGE_KEY, 0, 0, "APPDIR", 0, 0, 0, 0,
#else
    "Link1", "MENU", "LAUNCH|Launch utility", "Documents", "[HELD]", 0,
    "Guest utility", 0, BADGE_KEY, 0, 0, "APPDIR", 0, 0, 0, 0,
#endif
    "Link2", "AUTORUN", "Startup", "Documents", "[#First]", "--instance",
#endif
    0, 0, BADGE_KEY, "0", "7", "APPDIR", 0, 0, 0, 0};
TABLE(Shortcut, shortcuts);
#ifdef BADGE_IMAGE
badge = stream("#Icon." BADGE_KEY);
#else
// Single 1x1 BGRA pixel, DIB height includes the AND mask.
Stream *icon = stream("#Icon.Badge");
append(icon, 70);
icon->bytes[2] = icon->bytes[4] = 1;
icon->bytes[6] = icon->bytes[7] = 1;
icon->bytes[10] = 1;
icon->bytes[12] = 32;
icon->bytes[14] = 48;
icon->bytes[18] = 22;
icon->bytes[22] = 40;
icon->bytes[26] = 1;
icon->bytes[30] = 2;
icon->bytes[34] = 1;
icon->bytes[36] = 32;
icon->bytes[42] = 4;
encode(icon->bytes + 62, 4, 0xff4488dd);
#endif
#undef BADGE_KEY

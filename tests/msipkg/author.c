// Build-only Linux tool. Writes an original MSI fixture to stdout.
// Uses no system installer, C runtime or external format implementation.
#include "../../src/linux.h"
#include "../../src/bytes.h"
#include "../../src/encoding.h"
#include "values.h"
#define REQUIRE(x)                                                                                 \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(1);                                                                               \
    } while (0)
#if defined(SCOPED_TREE) || defined(CHOICE_DLL) || defined(LINK_APPLICATION)
enum { MiniFatSectors = 2, MaxStreams = 32 };
#else
enum { MiniFatSectors = 1, MaxStreams = 24 };
#endif
enum { Sector = 512, MaxText = 384 };
typedef struct {
    unsigned units, size, start;
    u16 name[32];
#if defined(THREADED_ACTION) || defined(SLICED_ACTION) || defined(RESIDENT_ACTION)
    u8 bytes[3585];
#elif defined(ACTION_DLL)
    u8 bytes[3072];
#else
    u8 bytes[MiniFatSectors == 2 ? 4095 : 2048];
#endif
} Stream;
static Stream streams[MaxStreams];
static unsigned count, strings, tables, columns;
static const char *values[MaxText];
static u16 references[MaxText];
static u16 column[4][128];
static Stream *catalog;
#ifdef CHOICE_DLL
// Negative fixtures link the excluded component to an uninstall action.
static int remove_extra, remove_folder;
#endif
#if defined(LARGE_CABINET) || defined(PAIR_DLL) || defined(LONG_SERVICE) || defined(GUARDED_ACTION)
static u8 file[4 * 1024 * 1024];
#elif defined(BADGE_IMAGE)
static u8 file[129 * 512];
#include "../msibadge/pack.h"
#else
static u8 file[16384 * MiniFatSectors];
#endif
static unsigned length(const char *s) {
    unsigned n = 0;
    while (s[n])
        ++n;
    return n;
}
static int same(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static unsigned intern(const char *s) {
    for (unsigned i = 1; i <= strings; i++)
        if (same(values[i], s)) {
            references[i]++;
            return i;
        }
    REQUIRE(strings + 1 < MaxText);
    values[++strings] = s;
    references[strings] = 1;
    return strings;
}
static unsigned alphabet(char ch) {
    if (ch >= 'a' && ch <= 'z')
        return ch - 'a' + 36;
    if (ch >= 'A' && ch <= 'Z')
        return ch - 'A' + 10;
    if (ch >= '0' && ch <= '9')
        return ch - '0';
    REQUIRE(ch == '.' || ch == '_');
    return ch == '.' ? 62 : 63;
}
static Stream *stream(const char *label) {
    REQUIRE(count < MaxStreams && length(label) <= 30);
    Stream *s = streams + count++;
    if (*label == 5) {
        while (*label)
            s->name[s->units++] = *label++;
    } else {
        if (*label == '#')
            label++;
        else
            s->name[s->units++] = 0x4840;
        while (*label) {
            unsigned a = alphabet(*label++);
            s->name[s->units++] = *label ? 0x3800 + a + 64 * alphabet(*label++) : 0x4800 + a;
        }
    }
    return s;
}
static unsigned append(Stream *s, unsigned size) {
    unsigned old = s->size;
    REQUIRE(size <= sizeof(s->bytes) - old);
    s->size += size;
    return old;
}
static void number(Stream *s, unsigned width, u32 value) {
    unsigned at = append(s, width);
    encode(s->bytes + at, width, value);
}
static void bytes(Stream *s, const char *v, unsigned n) {
    unsigned at = append(s, n);
    memcpy(s->bytes + at, v, n);
}
static void prop(Stream *s, unsigned id, unsigned type, unsigned val, const char *v) {
    unsigned index = decode(s->bytes + 52, 4);
    REQUIRE(index < 9);
    encode(s->bytes + 52, 4, index + 1);
    encode(s->bytes + 56 + 8 * index, 4, id);
    encode(s->bytes + 60 + 8 * index, 4, s->size - 48);
    number(s, 4, type);
    if (type == 30) {
        unsigned n = length(v) + 1;
        number(s, 4, n);
        bytes(s, v, n);
        append(s, (4 - n % 4) % 4);
    } else
        number(s, 4, val);
}
#if defined(LONG_SERVICE)
#include "../longsvc/content.h"
#elif defined(SERVICE_CABINET)
#include "../msisvc/content.h"
#ifdef COST_PHASE
#undef PACKAGE_X64
#undef PACKAGE_A64
#ifdef AUTO_INHERITED
#define PACKAGE_X64 "{0BF3D0F9-B516-4BC5-B3D8-640F8C6C47C0}"
#define PACKAGE_A64 "{B0F667A1-FF12-4E93-8158-A9D916BD5D4A}"
#elif defined(LISTED_PRODUCT)
#define PACKAGE_X64 "{59867094-7921-4211-88B5-67316160923A}"
#define PACKAGE_A64 "{6F32D190-2D9F-4358-8079-46EB2D6F7A5F}"
#elif defined(SCOPED_TREE)
#define PACKAGE_X64 "{59B13625-76B3-488F-9F23-8A796BA5C59D}"
#define PACKAGE_A64 "{F53EA35D-EE83-4126-9E1A-B01063B46194}"
#elif defined(FINAL_SCRIPT)
#define PACKAGE_X64 "{49D4CFA9-6627-4607-AF01-216E1800038A}"
#define PACKAGE_A64 "{1A756F29-6C97-4581-80C8-CA5A47052FAA}"
#elif defined(PATH_APPLICATION)
#define PACKAGE_X64 "{38D10D96-5190-4294-B4A2-241AC1F1991D}"
#define PACKAGE_A64 "{B099E989-6CD0-4234-8CDD-1026640772F7}"
#define APP_LONG_NAME "client.exe"
#elif defined(INSTALL_PATH)
#define PACKAGE_X64 "{6D5AF327-941A-4507-977A-E11E7B0C543B}"
#define PACKAGE_A64 "{6AB75A57-8D8B-46F8-8C4F-29857F4DD128}"
#elif defined(REGISTRY_WRITE)
#define PACKAGE_X64 "{E70801EA-1A40-46DD-8962-CC74B17ADA0A}"
#define PACKAGE_A64 "{F3BEF991-65B3-495D-B244-31BFB42083FC}"
#elif defined(MATH_APPLICATION)
#define PACKAGE_X64 "{0ACE6A0A-3153-4A5D-9AD8-08103ADC72D9}"
#define PACKAGE_A64 "{2B37C927-A56C-4C69-B50E-EAD45E3529F7}"
#define APP_LONG_NAME "client.exe"
#elif defined(NOTE_APPLICATION) && defined(BADGE_IMAGE)
#define PACKAGE_X64 "{BC5A1FB3-5E81-4C7E-93BE-44619B62A658}"
#define PACKAGE_A64 "{571C41C5-1BBE-4E8D-ADC3-10CC9A6B861E}"
#define APP_LONG_NAME PRODUCT_NAME ".exe"
#elif defined(NOTE_APPLICATION)
#define PACKAGE_X64 "{FE6DDD9B-B9F2-4550-B5E0-2459700947F1}"
#define PACKAGE_A64 "{25E56541-C76B-47E4-B0EA-C4F52C79EDBC}"
#define APP_LONG_NAME PRODUCT_NAME ".exe"
#elif defined(DUPLICATE_FILES)
#ifdef DUPLICATE_CONFLICT
#define PACKAGE_X64 "{E485B39A-635D-4FA9-8601-3F51156610C6}"
#define PACKAGE_A64 "{BE53EEAF-B324-41D5-BC89-F7664A9ABABF}"
#else
#define PACKAGE_X64 "{83C62E2D-AB75-4536-AE2E-19F2A252810D}"
#define PACKAGE_A64 "{D44E24F5-E1FE-4E77-8FD7-E63095312AD8}"
#endif
#define APP_LONG_NAME "\x95\x5c \x83\x5c.exe"
#elif defined(MAINTAIN_APPLICATION)
#define PACKAGE_X64 "{DE6C4901-7475-46FA-ACE2-BAB66876B687}"
#define PACKAGE_A64 "{7E78570D-4EF7-46BB-B74A-73956EE19AFB}"
#define APP_LONG_NAME "\x95\x5c \x83\x5c.exe"
#elif defined(LINK_APPLICATION)
#define PACKAGE_X64 "{D1B961BA-D9AF-4C35-95DC-87D122BBA6EC}"
#define PACKAGE_A64 "{7A6CEC82-77DC-4073-A3A2-C3182F0A1998}"
// CP932 for 表 ソ.exe. Both trail bytes are 0x5c.
#define APP_LONG_NAME "\x95\x5c \x83\x5c.exe"
#elif defined(SESSION_SERVICE)
#define PACKAGE_X64 "{AC38DFAD-5FD3-48E7-AD1C-BA8FF71200BD}"
#define PACKAGE_A64 "{30A8D9A2-A14A-4D6D-B2F3-3A877BC7C72B}"
#elif defined(SERVICE_PANEL)
#define PACKAGE_X64 "{530CC1D0-B2F4-4A41-9D80-A774F837BF16}"
#define PACKAGE_A64 "{49CB06BA-16C5-450F-827C-CCF6BD202EC1}"
#elif defined(SERVICE_CLIENT)
#define PACKAGE_X64 "{2EB3E6D2-0427-46C3-A71C-28F07C8BF1AB}"
#define PACKAGE_A64 "{40C2A8D3-A536-480B-AAE8-1547B90F22AC}"
#elif defined(BADGE_IMAGE)
#define PACKAGE_X64 "{CEDE9570-C9B4-43CE-AD50-EF4C2031B98C}"
#define PACKAGE_A64 "{C5D03055-B5A9-4003-9B60-D086C7B9077A}"
#elif defined(SHORTCUT_FILES)
#define PACKAGE_X64 "{23017835-B88E-483A-A93C-4702FAC87543}"
#define PACKAGE_A64 "{DB5508AA-7D66-43C3-8D9D-BED0A6ED2950}"
#elif defined(COMPONENT_DLL)
#define PACKAGE_X64 "{53311232-0973-4EC6-B430-0D29F2D40F74}"
#define PACKAGE_A64 "{D4C51C77-38BF-40C7-8CC7-32C7654A16A9}"
#elif defined(TARGET_DLL)
#define PACKAGE_X64 "{F20F55E7-A744-44BC-BB27-DC32256A3206}"
#define PACKAGE_A64 "{6731CFC5-122C-422F-87F2-CEB051DE1D0A}"
#elif defined(CHOICE_DLL)
#define PACKAGE_X64 "{4F6E797D-5EE7-4FE2-A1A1-0C1CD26BB9A2}"
#define PACKAGE_A64 "{B55D5902-C323-4085-80B0-55C6C8B56A14}"
#elif defined(LABEL_FEATURES)
#define PACKAGE_X64 "{690E02AD-FFF3-4F23-A26A-D21B0E96530D}"
#define PACKAGE_A64 "{887C7CE1-1BF1-474B-8BA3-DA59175A3A1B}"
#elif defined(SELECTED_CLIENT)
#define PACKAGE_X64 "{69E949A3-024C-4827-9911-823FB558747A}"
#define PACKAGE_A64 "{FDB9CF29-FE65-40BE-923B-70C35682A4D2}"
#elif defined(ACCESS_LISTS)
#define PACKAGE_X64 "{13BA3B27-63BC-4263-B692-03AF8E706758}"
#define PACKAGE_A64 "{5C1CF7E2-F57A-47A0-8060-AC034714FE21}"
#elif defined(FRESH_FOLDERS)
#define PACKAGE_X64 "{6FF91136-66BE-456A-A3DD-4A8BB11600BB}"
#define PACKAGE_A64 "{B55F31AC-F1F6-4032-8425-E16EDB0F5196}"
#elif defined(AUTHOR_DISK)
#define PACKAGE_X64 "{07604AEC-2449-4452-835D-8E4D763205FB}"
#define PACKAGE_A64 "{954C8B1E-7FE2-4985-8E9F-829AC7BA48DF}"
#elif defined(CLIENT_LINKS)
#define PACKAGE_X64 "{3E3C80C2-BE3C-4B27-9551-99D349090501}"
#define PACKAGE_A64 "{C4992D1C-86E1-47F1-B4A1-234B18705C7D}"
#elif defined(QUIET_SCRIPT)
#define PACKAGE_X64 "{CDECB441-797B-49C2-B078-6270CA6AD845}"
#define PACKAGE_A64 "{39624B02-2537-4CFC-B099-7CD1B99C281E}"
#else
#define PACKAGE_X64 "{1EB5F323-13E4-4537-A54F-71F1374DB3AD}"
#define PACKAGE_A64 "{E7528C32-2B87-4F9E-93DD-09FC80C18144}"
#endif
#endif
#elif defined(WITH_CABINET)
#include "../msicab/content.h"
#ifdef COST_CHOICES
#undef PACKAGE_X64
#undef PACKAGE_A64
#ifdef SHARED_CHOICES
#define PACKAGE_X64 "{2B643CA5-BC36-4E65-BA4D-DB847985E518}"
#define PACKAGE_A64 "{7D54D7F5-6D53-46ED-BCC3-F1B8F7F64B02}"
#else
#define PACKAGE_X64 "{599A9B08-2F7E-42BA-9B61-0197F9B24588}"
#define PACKAGE_A64 "{CC8982C1-EE54-4F04-B0F5-40173D686F1B}"
#endif
#endif
#ifdef LARGE_CABINET
#include "../msilarge/content.h"
#endif
#else
#define FIXTURE_WORD 8
#define FIXTURE_CABINET 0
#ifdef LABEL_FEATURES
#undef PACKAGE_X64
#undef PACKAGE_A64
#ifdef LABEL_BITS
#define PACKAGE_X64 "{9BC99225-F071-434B-996E-1166EBCC576D}"
#define PACKAGE_A64 "{FC77C6B3-EDD4-4B8B-B3D4-EB002A4811B6}"
#else
#define PACKAGE_X64 "{901A5029-FD30-4529-9C64-274E8DB54D8E}"
#define PACKAGE_A64 "{09BCD6DF-208C-4756-8CED-FAD087217311}"
#endif
#endif
#endif
#ifdef SEARCH_PRODUCT
#undef PACKAGE_X64
#undef PACKAGE_A64
#ifdef WIDE_FLAGS
#define PACKAGE_X64 "{EC770342-CAFE-45C2-8B32-12D2F0887FBA}"
#define PACKAGE_A64 "{CA15B4D0-D16B-409E-9764-41D3723BC008}"
#define UPGRADE_FLAGS_TYPE 0x2104
#else
#define UPGRADE_FLAGS_TYPE 0x2502
#define PACKAGE_X64 "{9CE8640B-1ABF-4FE6-942B-49D8AEAC0FE8}"
#define PACKAGE_A64 "{33E1E34D-E9AC-419D-B560-0E355044DAA7}"
#endif
#define FAMILY_ID "{79A232F3-EF29-4790-A677-D396FA26CF55}"
#endif
#ifdef LOCATOR_PRODUCT
#undef PACKAGE_X64
#undef PACKAGE_A64
#define PACKAGE_X64 "{B852C753-C9BD-4F45-9AF9-55C72F4CE975}"
#define PACKAGE_A64 "{2621B007-33AA-47FF-8582-131C80027420}"
#endif
#ifdef ACTION_DLL
#undef PACKAGE_X64
#undef PACKAGE_A64
#if defined(CACHED_DUAL) && defined(SLICED_ACTION)
#define PACKAGE_X64 "{05B417C7-BC90-486F-93D8-ED7261615E6C}"
#define PACKAGE_A64 "{AA1235B5-50A9-4077-8662-0683D7C6160C}"
#elif defined(CACHED_DUAL)
#define PACKAGE_X64 "{6750FE8E-4C85-4D1E-9269-28952119C080}"
#define PACKAGE_A64 "{FE165D85-F04A-4CD5-8D19-8CA22E9EE7D0}"
#elif defined(DUAL_EXE)
#define PACKAGE_X64 "{7E070D42-91A7-44F0-8396-CBFEFEA0E7C0}"
#define PACKAGE_A64 "{2FE3A7F0-579F-4324-B323-B9184BAE730E}"
#elif defined(SCHEDULE_TEST) && defined(START_SERVICE)
#define PACKAGE_X64 "{708B876A-45F1-4B85-BE86-533A2D9AFD81}"
#define PACKAGE_A64 "{52E60F39-9994-49E9-A2C7-D753CAC1F292}"
#elif defined(SCHEDULE_TEST)
#define PACKAGE_X64 "{CF0B19D7-2189-4B0C-B8B3-E5751BA819AB}"
#define PACKAGE_A64 "{2CF36F40-A801-4B09-A3A0-A7A3F691C749}"
#elif defined(ASSIGNMENT_TEST)
#define PACKAGE_X64 "{713AC6AA-0DDB-45B7-BA6D-9BD963CC3E90}"
#define PACKAGE_A64 "{2E13C9BD-A034-414A-94E0-BB979FDD32C2}"
#elif defined(SERVICE_CHECK) && defined(START_SERVICE)
#define PACKAGE_X64 "{3AE0E992-27A4-43B9-B4CA-C3206AE106D2}"
#define PACKAGE_A64 "{7DD46792-35C1-4E42-BB1E-7632F96CE73B}"
#elif defined(SERVICE_CHECK)
#define PACKAGE_X64 "{E318DF6F-E3C3-43B3-9B90-22F43312C756}"
#define PACKAGE_A64 "{38835084-409E-4515-BECF-7620A6A82C6C}"
#elif defined(RESIDENT_ACTION)
#define PACKAGE_X64 "{38878547-EA04-4BEB-97B6-5B3998F4CE71}"
#define PACKAGE_A64 "{893AC3F3-9394-429B-84F9-686195C19596}"
#elif defined(SLICED_ACTION)
#define PACKAGE_X64 "{4B4D9238-2F66-4227-9FEA-16D0A9B36BD2}"
#define PACKAGE_A64 "{20587C97-7DBF-4461-AB6E-968FEFCF823B}"
#elif defined(THREADED_ACTION)
#define PACKAGE_X64 "{698FE289-071D-49FA-B8AC-8F3907D36AFB}"
#define PACKAGE_A64 "{0590E147-045E-4D29-8BD7-E8A870409C47}"
#elif defined(GUARDED_ACTION)
#define PACKAGE_X64 "{CDB29D56-CB94-4CF8-B3CD-D6B884D1E51B}"
#define PACKAGE_A64 "{C636B6B2-1B8B-49EE-B5EE-7D59C18E7B6A}"
#elif defined(TENANT_ACTION) && defined(SERVICE_CABINET)
#define PACKAGE_X64 "{133F812D-A41B-4933-8CC3-60163F49C2EB}"
#define PACKAGE_A64 "{66A48168-04EB-4777-905E-1EC8D95CDFC7}"
#elif defined(TENANT_ACTION)
#define PACKAGE_X64 "{E8A18402-86BA-4BDB-998D-BAA8243D3BBB}"
#define PACKAGE_A64 "{487924FF-66BF-42AF-A189-60F26ACCE38E}"
#elif defined(PAIR_DLL)
#define PACKAGE_X64 "{AAFDE701-A631-4F8F-86CB-2AB6C5CD6ECA}"
#define PACKAGE_A64 "{EFEE11F1-ECA7-43C4-924B-AB8DF7D573C0}"
#elif defined(MANY_OBJECTS)
#define PACKAGE_X64 "{50A7757F-41ED-4944-986F-73AAA182960C}"
#define PACKAGE_A64 "{DFECB7D2-9DF8-49FB-A4C5-19E1D01721FF}"
#else
#define PACKAGE_X64 "{05C325CC-F588-47D0-A411-FC89DC620400}"
#define PACKAGE_A64 "{BA5924CD-10F0-4402-B920-5F551FE6389F}"
#endif
#endif
#ifdef SEQUENCE_PRODUCT
#undef PACKAGE_X64
#undef PACKAGE_A64
#ifdef SEQUENCE_FILES
#define PACKAGE_X64 "{C9E8101F-8F0A-43F0-B7AA-866CA03E6E04}"
#define PACKAGE_A64 "{F4993D41-F87B-46B7-BC78-0307A528B506}"
#else
#define PACKAGE_X64 "{83C990D0-02F1-4520-9250-0181B74C39D9}"
#define PACKAGE_A64 "{D698892B-3307-48DC-A9B4-A1512215B83E}"
#endif
#endif
static void summary(int arm) {
    Stream *s = stream("\005SummaryInformation");
    append(s, 56 + 9 * 8);
    encode(s->bytes, 2, 0xfffe);
    encode(s->bytes + 4, 4, 0x2000a);
    encode(s->bytes + 24, 4, 1);
    encode(s->bytes + 28, 8, 0x10684ff9f29f85e0ull);
    encode(s->bytes + 36, 8, 0xd9b3272b000891abull);
    encode(s->bytes + 44, 4, 48);
    prop(s, 1, 2, 932, 0);
    prop(s, 2, 30, 0, "Installation Database");
    prop(s, 3, 30, 0, PRODUCT_NAME);
    prop(s, 4, 30, 0, PROVIDER_NAME);
    prop(s, 7, 30, 0, arm ? "Arm64;1041" : "x64;1041");
    prop(s, 9, 30, 0, arm ? PACKAGE_A64 : PACKAGE_X64);
    prop(s, 14, 3, 500, 0);
    prop(s, 15, 3, FIXTURE_WORD, 0);
    prop(s, 19, 3, 2, 0);
    encode(s->bytes + 48, 4, s->size - 48);
}
typedef struct {
    const char *name;
    unsigned type;
} Col;
#ifdef LABEL_FEATURES
// Keep the two label fixtures in key order. The table stores whole
// columns, so each row move must also move the non-key cells. Compare
// the encoded integer values and string identifiers already in the file.
static unsigned disk_width(const Col *col) {
    return col->type & 0x800 ? 2 : col->type & 255;
}
static void order_rows(Stream *s, const Col *def, unsigned cols, unsigned rows) {
    unsigned stride = 0;
    for (unsigned k = 0; k < cols; k++) {
        unsigned width = disk_width(def + k);
        REQUIRE(width == 2 || width == 4);
        stride += width;
    }
    REQUIRE(stride * rows == s->size);
    for (unsigned i = 1; i < rows; i++) {
        for (unsigned j = i; j; j--) {
            int cmp = 0;
            unsigned offset = 0;
            for (unsigned k = 0; k < cols && !cmp; k++) {
                unsigned width = disk_width(def + k);
                if (def[k].type & 0x2000) {
                    u8 *now = s->bytes + offset + j * width;
                    u32 left = decode(now - width, width), right = decode(now, width);
                    cmp = (left > right) - (left < right);
                }
                offset += rows * width;
            }
            REQUIRE(cmp);
            if (cmp < 0)
                break;
            offset = 0;
            for (unsigned k = 0; k < cols; k++) {
                unsigned width = disk_width(def + k);
                u8 *now = s->bytes + offset + j * width;
                u32 temp = decode(now, width);
                encode(now, width, decode(now - width, width));
                encode(now - width, width, temp);
                offset += rows * width;
            }
        }
    }
}
#endif
static void table(const char *name, const Col *def, unsigned cols, const char *const *rows,
                  unsigned n) {
    REQUIRE(cols && n % cols == 0 && columns + cols <= 128);
    Stream *s = stream(name);
    number(catalog, 2, intern(name));
    tables++;
    for (unsigned k = 0; k < cols; k++) {
        unsigned type = def[k].type;
        column[0][columns] = intern(name);
        column[1][columns] = 0x8001 + k;
        column[2][columns] = intern(def[k].name);
        column[3][columns++] = type ^ 0x8000;
        unsigned width = type & 0x800 ? 2 : type & 255;
        for (unsigned i = k; i < n; i += cols) {
            const char *v = rows[i];
            u32 value = 0;
            if (!v)
                REQUIRE(type & 0x1000);
            else if (type == 0x0900) {
                REQUIRE(same(v, "1"));
                value = 1;
            } else if (type & 0x800)
                value = intern(v);
            else {
                while (*v) {
                    REQUIRE(*v >= '0' && *v <= '9');
                    value = 10 * value + (*v++ - '0');
                }
                value ^= width == 4 ? 0x80000000u : 0x8000;
            }
            number(s, width, value);
        }
    }
#ifdef LABEL_FEATURES
    order_rows(s, def, cols, n / cols);
#endif
}
#define N(x) (sizeof(x) / sizeof((x)[0]))
#define TABLE(name, rows) table(#name, name, N(name), rows, N(rows))
static void rows(int arm) {
    static const Col Property[] = {{"Property", 0x2d48}, {"Value", 0x0f00}};
    const char *props[] = {
#ifdef ACTION_DLL
                           "ORIGINAL", "initial",
                           "ABORT", "0",
#ifdef SERVICE_CHECK
                           "NEEDDNS","Dnscache", "NEEDROUTE","iphlpsvc",
                           "NEEDPROFILE","netprofm", "NEEDPROXY","WinHttpAutoProxySvc",
#endif
#endif
#ifdef SERVICE_CABINET
#ifdef REGISTER_PRODUCT
                           "UpgradeCode","{79A232F3-EF29-4790-A677-D396FA26CF55}",
#ifdef LISTED_PRODUCT
                           "ARPNOMODIFY","1",
                           "ARPPRODUCTICON","Badge",
#else
                           "ARPSYSTEMCOMPONENT","1",
#endif
#endif
#ifdef AUTHOR_DISK
                           "DiskPrompt", "Box [1]",
#endif
                           "ALLUSERS","1",
#ifdef FORMATTED_SERVICE
                           "BOX","IBoxTest","CALL","iboxtest",
                           "DNS","Dnscache","HELPER","iphlpsvc",
                           "PROF","profm","WINHTTP","WinHttpAutoProxySvc",
#endif
#ifdef SELECTED_CLIENT
                           "EXTRAS", "off",
#endif
#ifdef COST_PHASE
                           "SecureCustomProperties","PREVIOUS",
#endif
#endif
#ifdef SEARCH_PRODUCT
                           "UpgradeCode", FAMILY_ID,
                           "SecureCustomProperties",
                           "EARLIER;LATER;ATMIN;ATMAX;NOTJP;NOTEN;JAPAN;OTHER;BOTH",
#endif
#ifdef SEQUENCE_PRODUCT
                           "MAJOR", "initial",
                           "SecureCustomProperties","PREVIOUS",
#endif
                           "ProductCode",
                           arm ? PRODUCT_A64 : PRODUCT_X64,
                           "ProductLanguage",
                           "1041",
                           "ProductVersion",
                           "1.2.3",
                           "Manufacturer",
                           PROVIDER_NAME,
                           "ProductName",
                           PRODUCT_NAME,
                           "INSTALLLEVEL",
                           "1",
                           "Mode",
                           "Offline",
                           "Caption",
                           "\x93\xfa\x96\x7b"};
    TABLE(Property, props);
#ifdef COST_PHASE
    static const Col Upgrade[] = {{"UpgradeCode", 0x2d26}, {"VersionMin", 0x3d14},
                                  {"VersionMax", 0x3d14}, {"Language", 0x3dff},
                                  {"Attributes", 0x2502}, {"Remove", 0x1dff},
                                  {"ActionProperty", 0x0d48}};
    static const char *const limits[] = {
        "{79A232F3-EF29-4790-A677-D396FA26CF55}", 0, "1.0.0", 0, "1", 0, "PREVIOUS"};
    TABLE(Upgrade, limits);
    static const Col CustomAction[] = {{"Action", 0x2d48}, {"Type", 0x0502},
                                       {"Source", 0x1d48}, {"Target", 0x1dff}};
#ifdef CHOICE_DLL
    static const Col Binary[] = {{"Name", 0x2d48}, {"Data", 0x0900}};
    static const char *const binaries[] = {"GuestActions", "1"};
    TABLE(Binary, binaries);
#endif
    static const char *const setters[] = {
#ifdef TARGET_DLL
        "ChooseFolder", "1", "GuestActions", "SelectFolder",
#elif defined(CHOICE_DLL)
        "ChooseNotes", "1", "GuestActions", "SelectNotes",
#endif
#ifdef DUAL_EXE
        "ProbeMachine", "257", "GuestActions", "Machine",
        "Carry", "1", "GuestActions", "Carry",
        "CancelAction", "1", "GuestActions", "Cancel",
#endif
#ifdef QUIET_SCRIPT
#ifdef DUAL_EXE
        "RunJob", "3170", "APPDIR", "\"[#Second]\" --local verify",
#elif defined(BARE_PROGRAM)
        "RunJob", "3106", "APPDIR", "[HELD] --local verify",
#elif defined(DEFER_PROGRAM)
        "RunJob", "3170", "APPDIR", "\"[HELD]\" --local verify",
#endif
#ifdef FINAL_SCRIPT
        "SetIdentifier", "51", "ProductID", "test", "SetPrior", "51", "PREVIOUS", "unknown",
        "AfterExecute", "51", "LATE", "yes",
#endif
        "KeepName", "51", "HELD", "[#First]",
        "LaterAction", "3137", "SampleBinary", "CleanUp",
        "LateChange", "51", "APPDIR", "Other",
#endif
        "SaveFolder", "51", "OUTPUTDIR", "[APPDIR]",
        "CheckChoice", "51", "CHOICEOK", "[Privileged]",
        "ResetFolder", "51", "APPDIR", "Other"};
    TABLE(CustomAction, setters);
#endif
#ifdef ACTION_DLL
#include "../msidll/tables.h"
#endif
#ifdef SEQUENCE_PRODUCT
#include "../msiseq/actions.h"
#endif
#ifdef LOCATOR_PRODUCT
#include "../msiapp/locator.h"
#endif
#ifdef SEARCH_PRODUCT
#include "../msisearch/upgrade.h"
#endif
    static const Col Directory[] = {
        {"Directory", 0x2d48}, {"Directory_Parent", 0x1d48}, {"DefaultDir", 0x0fff}};
    static const char *const folders[] = {"TARGETDIR", 0,           "SourceDir",
#ifdef FRESH_FOLDERS
                                          "HOLD", "APPDIR", "Pending",
#ifdef SCOPED_TREE
                                          "SAME", "APPDIR", ".",
                                          "ALIAS", "TARGETDIR", "GuestApp",
                                          "A", "TARGETDIR", "Public sample library for extensive private folder testing 01",
                                          "B", "TARGETDIR", "Public sample library for extensive private folder testing 02",
                                          "C", "TARGETDIR", "Public sample library for extensive private folder testing 03",
                                          "D", "TARGETDIR", "Public sample library for extensive private folder testing 04",
                                          "E", "TARGETDIR", "Public sample library for extensive private folder testing 05",
                                          "F", "TARGETDIR", "Public sample library for extensive private folder testing 06",
                                          "G", "TARGETDIR", "Public sample library for extensive private folder testing 07",
                                          "H", "TARGETDIR", "Public sample library for extensive private folder testing 08",
                                          "I", "TARGETDIR", "Public sample library for extensive private folder testing 09",
#endif
#endif
#ifdef SHORTCUT_FILES
                                          "MENU", "TARGETDIR", "Programs",
                                          "AUTORUN", "TARGETDIR", "StartUp",
#endif
                                          "APPDIR",    "TARGETDIR", "GuestApp:."};
    TABLE(Directory, folders);
#ifdef DUPLICATE_FILES
#include "../msicopies/tables.h"
#endif
#ifdef REGISTRY_WRITE
#include "../msiregwrite/tables.h"
#endif
#ifdef INSTALL_PATH
    static const Col Environment[] = {
        {"Environment", 0x2d48}, {"Name", 0x0dff}, {"Value", 0x1f00}, {"Component_", 0x0d48}};
    static const char *const changes[] = {
        "SystemPath", "=-*Path", "[~];[APPDIR]", "Documents",
#ifdef REGISTRY_WRITE
        "NotApplied", "!*Path", "[~];old", "Dormant",
#endif
    };
    TABLE(Environment, changes);
#endif
#ifdef SHORTCUT_FILES
#include "../msishortcut/tables.h"
#endif
#ifdef FRESH_FOLDERS
    static const Col RemoveFile[] = {
        {"FileKey", 0x2d48}, {"Component_", 0x0d48}, {"FileName", 0x1fff},
        {"DirProperty", 0x0d48}, {"InstallMode", 0x0502}};
    const char *old_files[] = {
        "Old", "Documents", "OLD.TMP|Legacy.tmp", "TARGETDIR", "1",
        "Uninstall", "Documents", "Keep.tmp", "TARGETDIR", "2"};
#ifdef CHOICE_DLL
    if (remove_extra)
        old_files[6] = "Addendum";
#endif
    TABLE(RemoveFile, old_files);
    static const Col CreateFolder[] = {{"Directory_", 0x2d48}, {"Component_", 0x2d48}};
    const char *create[] = {
#ifdef SCOPED_TREE
        "SAME", "Documents", "A", "Documents", "B", "Documents", "C", "Documents",
        "D", "Documents", "E", "Documents", "F", "Documents", "G", "Documents",
        "H", "Documents", "I", "Documents",
#endif
        "HOLD", "Documents"};
#ifdef CHOICE_DLL
    if (remove_folder)
        create[1] = "Addendum";
#endif
    TABLE(CreateFolder, create);
#ifdef ACCESS_LISTS
    static const Col MsiLockPermissionsEx[] = {
        {"MsiLockPermissionsEx", 0x2d48}, {"LockObject", 0x0d48}, {"Table", 0x0d20},
        {"SDDLText", 0x0d00}, {"Condition", 0x1dff}};
#ifdef AUTO_INHERITED
#define PROTECTED_DACL "D:PAI"
#else
#define PROTECTED_DACL "D:P"
#endif
    static const char *const perms[] = {
        "JobObject", "Agent", "ServiceInstall",
        "D:(A;;CCDCLCSWRPWPDTLOCRSDRCWDWO;;;SY)(A;;LCRC;;;IU)(A;;0x10;;;BU)S:(AU;FA;WP;;;WD)", 0,
        "ReadGroup", "HOLD", "CreateFolder",
        PROTECTED_DACL "(A;;FA;;;SY)(A;OICIIO;GA;;;SY)(A;;FRFX;;;BU)(A;OICIIO;GRGX;;;BU)", 0,
        "ReadImage", "First", "File", PROTECTED_DACL "(A;;FRFX;;;WD)", "1",
        "Inactive", "HOLD", "CreateFolder", "D:P(A;;FR;;;BU)", "0"};
    TABLE(MsiLockPermissionsEx, perms);
#endif
#ifdef SELECTED_CLIENT
    static const Col RemoveRegistry[] = {
        {"RemoveRegistry", 0x2d48}, {"Root", 0x0502}, {"Key", 0x0fff},
        {"Name", 0x1fff}, {"Component_", 0x0d48}};
    static const char *const removed[] = {"Removing", "1", "Retired", "Previous", "Hidden"};
    TABLE(RemoveRegistry, removed);
#endif
#endif
    static const Col Component[] = {{"Component", 0x2d48},  {"ComponentId", 0x1d26},
                                    {"Directory_", 0x0d48}, {"Attributes", 0x0502},
                                    {"Condition", 0x1dff},  {"KeyPath", 0x1d48}};
    const char *components[] = {"Documents",
#ifdef SERVICE_PANEL
#ifdef SESSION_SERVICE
                                arm ? "{7AAC77ED-25AE-4088-8669-2EF70A08AEAA}"
                                    : "{5814E1CC-02BB-44BF-B7B0-8C1EA86DC618}",
#else
                                arm ? "{C41F64AD-DADB-4212-80D9-64372934FE20}"
                                    : "{BF3BD2C6-C00C-4E93-91EA-B1702D02EAC4}",
#endif
                                "APPDIR", "256", 0, "First",
                                "Monitor",
                                arm ? "{34BAF2CC-7A43-4073-9870-C60827F79BF0}"
                                    : "{1838DE32-F966-4DD9-9FAE-0BCDFDBA9506}",
                                "APPDIR", "256", 0, "Second",
#elif defined(SERVICE_CLIENT)
                                arm ? "{8F3DCC4C-BBE9-47B1-812A-2B90802CA928}"
                                    : "{9A083084-18C6-4749-B328-9FADECE668CA}",
                                "APPDIR", "256", 0, "First",
                                "Monitor",
                                arm ? "{237DF71C-3797-4723-858C-A8500714DA38}"
                                    : "{FB34BDBC-5FE8-440F-B19E-6D30A61D9D6E}",
                                "APPDIR", "256", 0, "Second",
#elif defined(MATH_APPLICATION)
                                arm ? "{7D09F1D5-450E-4116-8F67-4E2A826AE74D}"
                                    : "{C6352DA3-FD6A-45BB-A1BA-7B107C29FCF8}",
                                "APPDIR", "256", 0, "First",
                                "Arithmetic",
                                arm ? "{EBEF14BC-963D-4380-A1BC-4DF36241D210}"
                                    : "{49C16666-B4DE-4510-8676-35B411673EAF}",
                                "APPDIR", "256", 0, "Second",
#else
                                arm ? "{2D21CF4E-052B-4D41-88EF-C1F2835A1DE5}"
                                    : "{166E8884-B96D-4A01-80F2-0EB841CCD024}",
                                "APPDIR",
                                "256",
                                0,
                                "First",
#endif
#ifdef REGISTRY_WRITE
#ifdef SCOPED_TREE
                                "Implicit", "{7D7C3DB7-E591-4DA6-9085-0C156341E440}",
                                "ALIAS", "256", 0, 0,
#endif
                                "User", "{BE5CED3D-E152-4C20-ABF1-8B88AD7F0AA5}",
                                "APPDIR", "260", 0, "UserValue",
                                "Launch", "{0C6085D4-89EE-469D-B225-450C953A1021}",
                                "APPDIR", "260", 0, "MachinePath",
                                "Empty", "{06FFA341-8E19-494D-B6F5-31D9C22F53C0}",
                                "APPDIR", "260", 0, "EmptyKey",
                                "Dormant", 0, "APPDIR", "260", "EXTRAKEY", "NotSelected",
#endif
#ifdef COST_CHOICES
                                "Addendum", "{3CD7E1AC-124E-4DA3-A4EF-CFBE276BED93}",
                                "APPDIR", "256", "NOT OMITDOC", "Second",
#ifdef SELECTED_CLIENT
                                "Empty", "{75DC7036-2CE2-40D0-B0EA-FCE0EBE1CE41}",
                                "HOLD", "256", 0, 0,
                                "Hidden", "{67DBD4FB-0603-480B-82F8-7090FCF27EE5}",
                                "HOLD", "256", "ERASE", 0
#endif
#endif
    };
    TABLE(Component, components);
    static const Col Feature[] = {{"Feature", 0x2d26},    {"Feature_Parent", 0x1d26},
                                  {"Title", 0x1f40},      {"Description", 0x1fff},
                                  {"Display", 0x1502},    {"Level", 0x0502},
                                  {"Directory_", 0x1d48}, {"Attributes", 0x0502}};
#ifdef LABEL_FEATURES
    // The string pool uses code page 932. Main is メモ, help is 日本語メモ.
    static const char *const features[] = {
        "Main",
        0,
        "\x83\x81\x83\x82",
        "\x93\xfa\x96\x7b\x8c\xea\x83\x81\x83\x82",
        "1",
        "1",
        "APPDIR",
        "24",
        "Extras",
        "Main",
        "Notes",
        "Extra document",
        "1",
        "1",
        0,
        "8",
#ifdef LABEL_BITS
        "Source",
        "Main",
        "Source",
        0,
        "2",
        "1",
        0,
        "1",
        "Follow",
        "Main",
        "Follow",
        0,
        "3",
        "1",
        0,
        "2",
        "Advertise",
        "Main",
        "Advertise",
        0,
        "4",
        "1",
        0,
        "4",
        "Required",
        "Main",
        "Required",
        0,
        "5",
        "1",
        0,
        "16",
        "Supported",
        "Main",
        "Supported",
        0,
        "6",
        "1",
        0,
        "32",
        "Combined",
        "Main",
        "Combined",
        0,
        "7",
        "1",
        0,
        "33",
#endif
    };
#elif defined(COST_CHOICES)
    static const char *const features[] = {
        "Extras", "Main", "Addendum", 0, "1", "1", 0, "8",
        "Main", 0, "Documents", 0, "1", "1", "APPDIR", "24"};
#else
    static const char *const features[] = {"Main", 0, "Documents", 0, "1", "1", "APPDIR", "0"};
#endif
    TABLE(Feature, features);
    static const Col FeatureComponents[] = {{"Feature_", 0x2d26}, {"Component_", 0x2d48}};
#ifdef COST_CHOICES
    static const char *const links[] = {"Main", "Documents", "Extras", "Addendum",
#ifdef SHARED_CHOICES
                                        "Extras", "Documents",
#endif
#ifdef SELECTED_CLIENT
                                        "Main", "Empty", "Main", "Hidden"
#endif
    };
    static const Col Condition[] = {
        {"Feature_", 0x2d26}, {"Level", 0x2502}, {"Condition", 0x1fff}};
    static const char *const levels[] = {
        "Extras", "2", "EXTRAS = \"off\"", "Extras", "0", "EXTRAS = \"none\"",
        "Main", "0", "DISABLEALL"};
    TABLE(Condition, levels);
#elif defined(LABEL_FEATURES)
    static const char *const links[] = {
        "Main",     "Documents", "Extras",    "Documents",
#ifdef LABEL_BITS
        "Source",   "Documents", "Follow",    "Documents", "Advertise", "Documents",
        "Required", "Documents", "Supported", "Documents", "Combined",  "Documents",
#endif
    };
#else
#ifdef SERVICE_CLIENT
    static const char *const links[] = {"Main", "Documents", "Main", "Monitor"};
#elif defined(MATH_APPLICATION)
    static const char *const links[] = {"Main", "Documents", "Main", "Arithmetic"};
#elif defined(REGISTRY_WRITE)
    static const char *const links[] = {"Main", "Documents", "Main", "User", "Main", "Launch",
#ifdef SCOPED_TREE
                                        "Main", "Implicit",
#endif
                                        "Main", "Empty", "Main", "Dormant"};
#else
    static const char *const links[] = {"Main", "Documents"};
#endif
#endif
    TABLE(FeatureComponents, links);
    static const Col File[] = {{"File", 0x2d48},       {"Component_", 0x0d48}, {"FileName", 0x0fff},
                               {"FileSize", 0x0104},   {"Version", 0x1d48},    {"Language", 0x1d14},
                               {"Attributes", 0x1502}, {"Sequence", 0x0502}};
#ifdef SERVICE_CABINET
#ifdef SERVICE_CLIENT
#ifdef SERVICE_PANEL
    const char *monitor_size = arm ? "6144" : "6656";
#else
    const char *monitor_size = "3072";
#endif
    const char *files[] = {"First", "Documents", "job.exe", read_service(arm), 0, 0, "0", "1",
                           "Second", "Monitor", "monitor.exe", monitor_size, 0, 0, "0", "2"};
#elif defined(MATH_APPLICATION)
    const char *files[] = {"First", "Documents", APP_LONG_NAME, read_service(arm), 0, 0, "0", "1",
                           "Second", "Arithmetic", "math.dll", "2048", 0, 0, "0", "2"};
#elif defined(LINK_APPLICATION)
    const char *files[] = {"First", "Documents", "APP.EXE|" APP_LONG_NAME, read_service(arm),
                           0, 0, "0", "1"};
#elif defined(DUAL_EXE)
    const char *files[] = {"First", "Documents", "job.exe", read_service(arm), 0, 0, "0", "1",
                           "Second", "Documents", "helper.exe", "29363712", 0, 0, "0", "2"};
#elif defined(SELECTED_CLIENT)
    const char *files[] = {"First", "Documents", "job.exe", read_service(arm), "2.3.4.5",
                           "1041", "512", "1",
                           "Second", "Addendum", "Note.txt", "11", 0, 0, "512", "2"};
    static const Col MsiFileHash[] = {{"File_", 0x2d48}, {"Options", 0x0502}, {"HashPart1", 0x0104},
                                      {"HashPart2", 0x0104}, {"HashPart3", 0x0104}, {"HashPart4", 0x0104}};
    // Artificial tuple for the never-reuse profile. A real destination
    // with this name is rejected even if its bytes would have matched.
    static const char *const hashes[] = {"Second", "0", "1", "2", "3", "4"};
    TABLE(MsiFileHash, hashes);
#else
    const char *files[]={"First","Documents","job.exe",read_service(arm),0,0,"0","1"};
#endif
#else
#ifndef LARGE_CABINET
#define FIRST_LENGTH "19"
#define SECOND_LENGTH "11"
    _Static_assert(sizeof(PAYLOAD_A) - 1 == 19 && sizeof(PAYLOAD_B) - 1 == 11, "file lengths");
#endif
    static const char *const files[] = {
        "First",  "Documents", "One.txt", FIRST_LENGTH,  0, 0, "0", "1",
#ifdef COST_CHOICES
        "Second", "Addendum", "Two.txt", SECOND_LENGTH, 0, 0, "0", "2"};
#else
        "Second", "Documents", "Two.txt", SECOND_LENGTH, 0, 0, "0", "2"};
#endif
#endif
    TABLE(File, files);
    static const Col Media[] = {{"DiskId", 0x2502},      {"LastSequence", 0x0502},
                                {"DiskPrompt", 0x1f40},  {"Cabinet", 0x1dff},
                                {"VolumeLabel", 0x1d20}, {"Source", 0x1d48}};
#ifdef SERVICE_CABINET
#if defined(SELECTED_CLIENT) || defined(DUAL_EXE) || defined(MATH_APPLICATION) || defined(SERVICE_CLIENT)
    static const char *const media[] = {"1", "2", 0, FIXTURE_CABINET, 0, 0};
#elif defined(AUTHOR_DISK)
    static const char *const media[] = {"1", "1", "Disk one", FIXTURE_CABINET, 0, 0};
#else
    static const char *const media[] = {"1", "1", 0, FIXTURE_CABINET, 0, 0};
#endif
#ifndef LINK_APPLICATION
    static const Col ServiceInstall[]={
        {"ServiceInstall",0x2d48},{"Name",0x0dff},{"DisplayName",0x1fff},
        {"ServiceType",0x0104},{"StartType",0x0104},{"ErrorControl",0x0104},
        {"LoadOrderGroup",0x1dff},{"Dependencies",0x1dff},{"StartName",0x1dff},
        {"Password",0x1dff},{"Arguments",0x1dff},{"Component_",0x0d48},{"Description",0x1fff}};
    static const char *const service[]={"Agent",
#ifdef FORMATTED_SERVICE
        "[BOX]-F64A19D5", "[Caption] [Mode]", "16", "2", "1", 0,
        "[DNS][~][HELPER][~]net[PROF][~][WINHTTP][~][~]", 0, 0,
#ifdef SERVICE_COMMAND
        "--label \"[Caption] [Mode]\"",
#else
        0,
#endif
        "Documents", "[Caption] v[ProductVersion] ([Mode])"};
#elif defined(REQUIRED_SERVICES)
        "IBoxTest-F64A19D5","InchikiBox Boot Job",
        "16","2","1",0,"Dnscache[~]iphlpsvc[~]netprofm[~]WinHttpAutoProxySvc[~][~]",
        0,0,0,"Documents","Local test service with four per-session network services."};
#else
        "IBoxTest-F64A19D5","InchikiBox Boot Job","16","2","1",0,0,0,0,0,"Documents",0};
#endif
    TABLE(ServiceInstall, service);
#endif
#ifdef START_SERVICE
    static const Col ServiceControl[] = {
        {"ServiceControl", 0x2d48}, {"Name", 0x0dff}, {"Event", 0x0502},
        {"Arguments", 0x1dff}, {"Wait", 0x1502}, {"Component_", 0x0d48}};
    static const char *const control[] = {
        "Manage",
#ifdef FORMATTED_SERVICE
        "[CALL]-f64a19d5",
#else
        "IBoxTest-F64A19D5",
#endif
        "163",
#ifdef CONTROL_ARGUMENTS
        "[Caption] [Mode][~]two words[~]v[ProductVersion]",
#else
        0,
#endif
        0, "Documents"};
    TABLE(ServiceControl, control);
#endif
#else
    static const char *const media[] = {"1", "2", 0, FIXTURE_CABINET, 0, 0};
#endif
    TABLE(Media, media);
    static const Col InstallExecuteSequence[] = {
        {"Action", 0x2d48}, {"Condition", 0x1dff}, {"Sequence", 0x1502}};
    static const char *const steps[] = {
#ifdef ACTION_DLL
#ifdef PAIR_DLL
        "LaunchConditions",0,"605",
#else
        "LaunchConditions",0,"600",
#endif
        "Carry",0,"340",
#if defined(SERVICE_CHECK)
        "CheckServices",0,"599",
#elif defined(PAIR_DLL)
        "VerifyStart",0,"599",
        "VerifyEnd",0,"601",
#endif
        "CancelAction","ABORT = \"1\"","346",
        "ProbeMachine",0,"337",
#endif
#ifdef SEQUENCE_PRODUCT
        "LaunchConditions",0,"599",
        "AppSearch",0,"300",
        "OnlyIfRequested","FAIL","337",
        "Compose",0,"315",
        "FindRelatedProducts",0,"25",
        "SaveInput","MAJOR","274",
        "Disabled",0,"0",
#endif
#if !defined(SEQUENCE_PRODUCT) || defined(SEQUENCE_FILES)
#ifdef SEARCH_PRODUCT
        "FindRelatedProducts",0,"25",
#endif
#ifdef LOCATOR_PRODUCT
        "AppSearch",0,"300",
#endif
        "CostInitialize",  0, "800",  "FileCost",          0, "900",  "CostFinalize", 0, "1000",
#ifdef COST_PHASE
        "CheckChoice", "&Main=3 AND $Documents=3 AND NOT PREVIOUS", "1397",
        "MigrateFeatureStates", 0, "1200",
#ifdef TARGET_DLL
        "ChooseFolder", 0, "1250",
#elif defined(CHOICE_DLL)
        "ChooseNotes", 0, "1250",
#endif
        "SaveFolder", 0, "1001",
        "ResetFolder", "RELOCATE", "1002",
        "InstallValidate", "CHOICEOK AND OUTPUTDIR = \"C:\\Inchiki\\GuestApp\\\"", "1400",
#else
        "InstallValidate", 0, "1400",
#endif
        "InstallInitialize", 0, "1500",
#ifdef CLIENT_LINKS
#ifdef MAINTAIN_APPLICATION
        "RemoveShortcuts", 0, "3200",
#ifdef DUPLICATE_FILES
        "RemoveDuplicateFiles", 0, "3400",
        "DuplicateFiles", 0, "4210",
#endif
        "RemoveFiles", 0, "3500",
        "RemoveFolders", 0, "3600",
#endif
#ifdef FRESH_FOLDERS
        "RemoveRegistryValues", 0, "2600",
        "RemoveShortcuts", 0, "3200",
        "RemoveEnvironmentStrings", 0, "3300",
        "RemoveFiles", 0, "3500",
        "RemoveFolders", 0, "3600",
        "CreateFolders", 0, "3700",
#endif
#ifdef SHORTCUT_FILES
        "CreateShortcuts", 0, "4500",
#endif
#ifdef REGISTRY_WRITE
        "WriteRegistryValues", 0, "5000",
#endif
#ifdef INSTALL_PATH
        "WriteEnvironmentStrings", 0, "5200",
#endif
#ifdef FINAL_SCRIPT
        "SetIdentifier", "HASKEY", "5901",
        "SetPrior", "STALE", "5902",
        "RegisterUser", 0, "6000",
        "Uncertain", "UNCERTAIN AND ($Absent=3 OR $Documents=2)", "6201",
        "NoReference", "NOT ($Absent=3 OR $Documents=3)", "6202",
        "Ambiguous", "MISSING AND ($Absent=3 XOR $Documents=3)", "6203",
        "PublishFeatures", "NOT NOFEATURE", "6300",
        "PublishProduct", 0, "6400",
        "InstallExecute", "NOT Installed", "6500",
        "RemoveExistingProducts", 0, "6501",
        "AfterExecute", "TOOLATE", "6502",
#else
        "PublishFeatures", 0, "6300",
#endif
        "ProcessComponents", 0, "1600",
        "UnpublishFeatures", 0, "1800",
#endif
#ifdef QUIET_SCRIPT
        "LaterAction", "NOT HELD", "1502",
        "KeepName", "CHOICEOK", "1501",
        "LateChange", "MOVEIT", "1503",
#ifdef TARGET_DLL
        "InstallFiles", "HELD = \"C:\\Inchiki\\Chosen\\job.exe\" OR "
                        "HELD = \"C:\\Inchiki\\\x95\x5c \x83\x5c\\job.exe\"", "4000",
#elif defined(LINK_APPLICATION)
        "InstallFiles", "HELD = \"C:\\Inchiki\\GuestApp\\" APP_LONG_NAME "\"", "4000",
#elif defined(FINAL_SCRIPT)
        "InstallFiles", "HELD = \"C:\\Inchiki\\GuestApp\\job.exe\" AND ($NoSuch=3 OR $Documents=3)", "4000",
#else
        "InstallFiles", "HELD = \"C:\\Inchiki\\GuestApp\\job.exe\"", "4000",
#endif
#else
        "InstallFiles", 0, "4000",
#endif
#ifdef SERVICE_CABINET
#ifdef DEFER_PROGRAM
        "RunJob", "$Documents=3", "5001",
#endif
#ifndef LINK_APPLICATION
        "InstallServices",0,"5800",
#endif
#ifdef SCHEDULE_TEST
        "SetScheduled",0,"5801",
        "BadScheduled","BADENTRY","5802",
        "RunScheduled",0,"5803",
        "AgainScheduled","DUPLICATE","5804",
        "ChangeScheduled",0,"5805",
#endif
#ifdef START_SERVICE
        "StartServices",0,"5900",
        "StopServices",0,"1900",
        "DeleteServices",0,"2000",
#endif
#ifdef REGISTER_PRODUCT
        "RegisterProduct",0,"6100",
#endif
#endif
        "InstallFinalize",
#ifdef SEQUENCE_FILES
        "RESULT = \"initial/#10/26300\"",
#else
        0,
#endif
        "6600"
#endif
    };
    TABLE(InstallExecuteSequence, steps);
#ifdef QUIET_SCRIPT
    static const char *const dialogs[] = {"LateChange", 0, "1001"};
    table("InstallUISequence", InstallExecuteSequence, N(InstallExecuteSequence),
          dialogs, N(dialogs));
    table("AdminExecuteSequence", InstallExecuteSequence, N(InstallExecuteSequence),
          dialogs, N(dialogs));
#endif
}
static void schema(void) {
    Stream *cols = stream("_Columns");
    for (unsigned k = 0; k < 4; k++)
        for (unsigned i = 0; i < columns; i++)
            number(cols, 2, column[k][i]);
#ifdef LABEL_FEATURES
    static const Col names[] = {{"Name", 0x2d40}};
    static const Col fields[] = {
        {"Table", 0x2d40}, {"Number", 0x2502}, {"Name", 0x0d40}, {"Type", 0x0502}};
    order_rows(catalog, names, N(names), tables);
    order_rows(cols, fields, N(fields), columns);
#endif
    Stream *pool = stream("_StringPool"), *text = stream("_StringData");
    number(pool, 4, 932);
    for (unsigned i = 1; i <= strings; i++) {
        unsigned n = length(values[i]);
        number(pool, 2, n);
        number(pool, 2, references[i]);
        bytes(text, values[i], n);
    }
}
static unsigned order[MaxStreams];
static int before(const Stream *a, const Stream *b) {
    if (a->units != b->units)
        return a->units < b->units;
    for (unsigned i = 0; i < a->units; i++)
        if (a->name[i] != b->name[i])
            return a->name[i] < b->name[i];
    quit(1);
}
static u8 *entry(unsigned id, const u16 *name, unsigned units, unsigned start, unsigned bytes) {
    u8 *p = file + 1024 + 128 * id;
    for (unsigned i = 0; i < units; i++)
        encode(p + 2 * i, 2, name[i]);
    encode(p + 64, 2, 2 * (units + 1));
    p[66] = 2;
    p[67] = 1;
    memset(p + 68, 0xff, 12);
    encode(p + 116, 4, start);
    encode(p + 120, 4, bytes);
    return p;
}
static unsigned tree(unsigned low, unsigned high, unsigned depth) {
    if (low == high)
        return ~0u;
    unsigned i = (low + high) / 2;
    Stream *s = streams + order[i];
    u8 *p = entry(i + 1, s->name, s->units, s->start, s->size);
    if (depth && (2u << depth) > count + 1)
        p[67] = 0;
    encode(p + 68, 4, tree(low, i, depth + 1));
    encode(p + 72, 4, tree(i + 1, high, depth + 1));
    return i + 1;
}
#if defined(PAIR_DLL) || defined(GUARDED_ACTION)
#include "../msipair/pack.h"
#endif
static unsigned pack(void) {
#if defined(SERVICE_CABINET) && !defined(PAIR_DLL) && !defined(GUARDED_ACTION)
    int mini_cabinet = 0;
#endif
    unsigned dirs = (count + 4) / 4, mf = 1 + dirs, first = mf + MiniFatSectors, used = 0;
    u8 *fat = file + 512, *mini = file + (mf + 1) * 512, *data = mini + 512 * MiniFatSectors;
    memset(fat, 0xff, 512);
    memset(mini, 0xff, 512 * MiniFatSectors);
    for (unsigned i = 0; i < count; i++) {
        Stream *s = streams + i;
        unsigned j = i;
        while (j && before(s, streams + order[j - 1])) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = i;
#ifdef BADGE_IMAGE
        if (s == badge)
            continue;
#endif
#if defined(LARGE_CABINET) || defined(SERVICE_CABINET) || defined(PAIR_DLL) || \
    defined(GUARDED_ACTION)
        if (i + 1 == count) {
#if defined(SERVICE_CABINET) && !defined(PAIR_DLL) && !defined(GUARDED_ACTION) && !defined(LONG_SERVICE)
            // Place the complete small cabinet in the CFB mini stream.
            if (s->size + service_bytes < 4096) {
                bytes(s, (const char *)service_data, service_bytes);
                mini_cabinet = 1;
            } else
#endif
                continue;
        }
#if defined(SERVICE_CABINET) && defined(PAIR_DLL)
        if (i + 3 == count)
            continue; // The cabinet precedes the two Binary streams.
#endif
#endif
        s->start = used;
        unsigned chunks = (s->size + 63) / 64;
        REQUIRE(chunks && used + chunks <= 128 * MiniFatSectors);
        memcpy(data + 64 * used, s->bytes, s->size);
        for (unsigned k = 0; k < chunks; k++, used++)
            encode(mini + used * 4, 4, k + 1 == chunks ? ~1u : used + 1);
    }
    unsigned sectors = (used + 7) / 8;
    encode(file, 8, 0xe11ab1a1e011cfd0ull);
    encode(file + 24, 2, 62);
    encode(file + 26, 2, 3);
    encode(file + 28, 2, 0xfffe);
    encode(file + 30, 2, 9);
    encode(file + 32, 2, 6);
    encode(file + 44, 4, 1);
    encode(file + 48, 4, 1);
    encode(file + 56, 4, 4096);
    encode(file + 60, 4, mf);
    encode(file + 64, 4, MiniFatSectors);
    encode(file + 68, 4, ~1u);
    memset(file + 80, 0xff, 512 - 80);
    encode(fat, 4, ~2u);
    for (unsigned i = 1; i < first + sectors; i++)
        encode(fat + 4 * i, 4, i == dirs || i + 1 == first || i + 1 == first + sectors ? ~1u : i + 1);
    unsigned total = first + sectors;
#if defined(PAIR_DLL) || defined(GUARDED_ACTION)
#if defined(SERVICE_CABINET) && defined(PAIR_DLL)
    total = service_pack(streams + count - 3, total);
#endif
    total = action_pack(streams + count - 1, total);
#elif defined(SERVICE_CABINET)
    if (!mini_cabinet)
        total = service_pack(streams + count - 1, total);
#elif defined(LARGE_CABINET)
    total = big_pack(streams + count - 1, total);
#endif
#ifdef BADGE_IMAGE
    total = pack_badge(total);
#endif
    u8 *root = entry(0, u"Root Entry", 10, first, used * 64);
    root[66] = 5;
    encode(root + 76, 4, tree(0, count, 0));
    encode(root + 80, 4, 0xc1084);
    root[88] = 0xc0;
    root[95] = 0x46;
    return (1 + total) * 512;
}
#ifdef CACHED_DUAL
#include "../msicachestart/cache.h"
#endif
void boot(u64 *args) {
#ifdef CHOICE_DLL
    if (args[0] == 3) {
        remove_extra = same((const char *)args[3], "RemoveFiles");
        remove_folder = same((const char *)args[3], "RemoveFolders");
        REQUIRE(remove_extra || remove_folder);
    } else
#endif
        REQUIRE(args[0] == 2);
    const char *name = (const char *)args[2];
    int arm = same(name, "aarch64");
    REQUIRE(arm || same(name, "x86_64"));
    catalog = stream("_Tables");
    rows(arm);
    schema();
    summary(arm);
#ifdef CHOICE_DLL
    // The installer service PE comes from stdin. The separate, authored
    // action DLL fits in one mini stream before the regular cabinet.
    Stream *dll = stream("#Binary.GuestActions");
    for (;;) {
        REQUIRE(dll->size < sizeof dll->bytes);
        long n = call(Read, 3, dll->bytes + dll->size, sizeof dll->bytes - dll->size);
        REQUIRE(n >= 0);
        if (!n)
            break;
        dll->size += n;
    }
#ifdef TARGET_DLL
    REQUIRE(dll->size == (arm ? 2560u : 2048u));
#else
    REQUIRE(dll->size == 3072);
#endif
#endif
#if defined(WITH_CABINET) && !defined(DUAL_EXE)
    make_cabinet();
#endif
#ifdef GUARDED_ACTION
    stream("#Binary.GuestActions"); // regular FAT stream populated by action_pack
#elif defined(ACTION_DLL)
    Stream *dll = stream("#Binary.GuestActions");
    for (;;) {
#ifdef PAIR_DLL
        if (dll->size == 2560)
            break;
        long bytes = call(Read, 0, dll->bytes + dll->size, 2560 - dll->size);
#else
        long bytes = call(Read, 0, dll->bytes + dll->size, sizeof(dll->bytes) - dll->size);
#endif
        REQUIRE(bytes >= 0);
        if (!bytes)
            break;
        append(dll, bytes);
    }
#if defined(THREADED_ACTION) || defined(RESIDENT_ACTION)
    REQUIRE(dll->size == (arm ? 3584 : 3072));
#elif defined(SLICED_ACTION)
    REQUIRE(dll->size == (arm ? 3072 : 2560));
#elif defined(ATTACH_ERROR)
    REQUIRE(dll->size == 2048);
#else
    REQUIRE(dll->size == 2560);
#endif
#ifdef PAIR_DLL
    stream("#Binary.Quality");
#endif
#ifdef MANY_OBJECTS
    bytes(stream("#Binary.One"), "111", 3);
    bytes(stream("#Binary.Two"), "2222", 4);
    bytes(stream("#Binary.Three"), "33333", 5);
    bytes(stream("#Binary.Four"), "444444", 6);
    bytes(stream("#Binary.Five"), "5555555", 7);
#endif
#endif
#ifdef DUAL_EXE
    make_cabinet();
#endif
    unsigned n = pack();
#ifdef CACHED_DUAL
    emit_cache(n);
#else
    REQUIRE(call(Write, 1, file, n) == n);
#endif
    quit(0);
}

// The panel discovers its synthetic child from the local device tree.
// The only durable state is the driver's pair of typed node properties.
#include "../appdesk/api.h"
#undef CHECK
#include "../setupedit/edit.h"
#include "../ifacekeys/key.h"
#include "../ifacelive/custom.h"
API U CM_Locate_DevNodeW(U *, const W *, U);
API U CM_Get_Device_IDW(U, W *, U, U);
API U CM_Get_Device_ID_List_SizeW(U *, const W *, U);
API U CM_Get_Device_ID_ListW(const W *, W *, U, U);
API U CM_Enumerate_Classes(U, B *, U);
API U CM_Get_Device_Interface_ListW(const B *, const W *, W *, U, U);
API U CM_Get_DevNode_PropertyW(U, const InterfaceKey *, U *, B *, U *, U);
API U CM_Get_DevNode_Status(U *, U *, U, U);
API int SetupDiGetDeviceRegistryPropertyW(H, Entry *, U, U *, B *, U, U *);
API int SetupDiGetDevicePropertyW(H, Entry *, const InterfaceKey *, U *, B *, U, U *, U);
API int SetupDiGetDeviceInterfacePropertyW(H, Entry *, const InterfaceKey *, U *, B *, U, U *, U);

static W tree_id[64], device_id[64], path[128], friendly[64];
static H inventory, pad;
static Entry tree = {.size = 32}, item = {.size = 32}, face = {.size = 32};
static U selected, recorded, pending, number_keys;
static const W *message;
static int warning, confirming;

static void select_item(int child) {
    Entry out = {.size = 32};
    Entry *wanted = child ? &item : &tree;
    CHECK(SetupDiSetSelectedDevice(inventory, wanted) &&
              SetupDiGetSelectedDevice(inventory, &out) && wanted->value == out.value &&
              wanted->reserved == out.reserved,
          11);
    selected = out.value;
    confirming = number_keys = 0;
    warning = 0;
    message = child ? L"数字キーで管理番号を入力できます" : L"下の装置を選ぶと設定できます";
}
static void open_inventory(void) {
    U root, count, n, type, status, problem;
    B id[16];
    CHECK(!CM_Locate_DevNodeW(&root, 0, 0) && !CM_Get_Device_IDW(root, tree_id, COUNT(tree_id), 0),
          12);
    CHECK(!CM_Get_Device_ID_List_SizeW(&count, tree_id, 0x120) && count > 2 &&
              count < COUNT(device_id) && !CM_Get_Device_ID_ListW(tree_id, device_id, count, 0x120),
          13);
    CHECK(!CM_Enumerate_Classes(0, id, 1) && same_guid(id, class_id), 14);
    CHECK(!CM_Get_Device_Interface_ListW(id, device_id, path, COUNT(path), 0) && path[0], 15);
    inventory = SetupDiCreateDeviceInfoListExW(0, 0, 0, 0);
    CHECK(inventory && inventory != (H)-1, 16);
    CHECK(SetupDiOpenDeviceInfoW(inventory, tree_id, 0, 0, &tree) && tree.value == root, 17);
    CHECK(SetupDiOpenDeviceInfoW(inventory, device_id, 0, 0, &item), 18);
    CHECK(SetupDiOpenDeviceInterfaceW(inventory, path, 1, &face), 19);
    CHECK(SetupDiGetDeviceRegistryPropertyW(inventory, &item, 12, &type, (B *)friendly,
                                            sizeof friendly, &n) &&
              type == 1 && n >= 4 && n <= sizeof friendly && !friendly[n / 2 - 1],
          20);
    CHECK(!CM_Get_DevNode_Status(&status, &problem, item.value, 0) && !problem && (status & 8), 21);
    B on = 0;
    CHECK(SetupDiGetDeviceInterfacePropertyW(inventory, &face, &enabled, &type, &on, 1, &n, 0) &&
              n == 1 && type == 17 && on == 255,
          22);
    pad = CreateFileW(path, 0xc0000000u, 0, 0, 3, 0, 0);
    CHECK(pad && pad != (H)-1, 23);
    select_item(1);
}
static void close_inventory(void) {
    CHECK(CloseHandle(pad) && SetupDiDeleteDeviceInterfaceData(inventory, &face) &&
              SetupDiDeleteDeviceInfo(inventory, &item) &&
              SetupDiDeleteDeviceInfo(inventory, &tree) && SetupDiDestroyDeviceInfoList(inventory),
          24);
}
static U read_setting(void) {
    U first = 0, second = 0, kind = 0, used = 0, n = 4;
    int got =
        SetupDiGetDevicePropertyW(inventory, &item, &number_key, &kind, (B *)&first, 4, &used, 0);
    if (!got)
        CHECK(GetLastError() == 1168, 25);
    else
        CHECK(used == 4 && kind == 7 && first && first <= 99, 26);
    U rc = CM_Get_DevNode_PropertyW(item.value, &number_key, &kind, (B *)&second, &n, 0);
    CHECK(got ? !rc && n == 4 && kind == 7 && first == second : rc == 37, 27);
    W caption[32];
    n = sizeof caption;
    rc = CM_Get_DevNode_PropertyW(item.value, &title_key, &kind, (B *)caption, &n, 0);
    CHECK(got ? !rc && kind == 18 && n == sizeof title_text : rc == 37, 28);
    if (got)
        for (U i = 0; i < COUNT(title_text); ++i)
            CHECK(caption[i] == title_text[i], 29);
    return first;
}
static void reload(void) {
    recorded = read_setting();
    pending = recorded;
    number_keys = confirming = warning = 0;
    message =
        recorded ? L"登録済みの管理番号を読み込みました" : L"管理番号を入力してください  01 - 99";
}
static void commit_number(U value) {
    U n, out;
    confirming = number_keys = 0;
    if (!WriteFile(pad, &value, 4, &n, 0) || n != 4) {
        warning = 1;
        message = L"装置に書き込めませんでした";
        return;
    }
    CHECK(ReadFile(pad, &out, 4, &n, 0) && n == 4 && out == value, 30);
    reload();
    CHECK(recorded == value, 31);
    message = recorded ? L"管理番号を装置に保存しました" : L"管理番号を削除しました";
}

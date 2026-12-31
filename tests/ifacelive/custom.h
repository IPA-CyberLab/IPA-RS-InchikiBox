// Private test property keys. There is no host device or registry value.
#define CUSTOM_KEY(id)                                                                             \
    { 0xf809c668, 0x5fa1, 0x4d32, {0xbe, 0xd4, 0x8e, 0xe7, 0x22, 0xcb, 0x59, 0x27}, id }
static const InterfaceKey title_key = CUSTOM_KEY(2), number_key = CUSTOM_KEY(5);
static const W title_text[] = L"仮想装置の状態";

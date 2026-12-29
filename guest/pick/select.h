// File-only member selection. The service broker validates the request
// flag, mounted path and single property before delivering this message.
API D IbStageSelectedFiles(D);
static D select_request(D h, W *option) {
    D status = MsiSetPropertyW(h, L"TARGETDIR", L"C:\\Inchiki");
    if (!status && *option == '+') {
        status = MsiDoActionW(h, L"AppSearch");
        option++;
    }
    if (!status && *option) {
        W *key = option;
        while (*option && *option != '=')
            option++;
        if (!*option || option == key || !option[1])
            return 1639;
        *option++ = 0;
        status = MsiSetPropertyW(h, key, option);
    }
    if (!status)
        status = MsiDoActionW(h, L"CostInitialize");
    if (!status)
        status = MsiDoActionW(h, L"FileCost");
    if (!status)
        status = MsiDoActionW(h, L"CostFinalize");
    return status ? status : IbStageSelectedFiles(h);
}

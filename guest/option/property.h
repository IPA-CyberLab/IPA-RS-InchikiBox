// A separate, installer-only service image. The broker already verified
// the exact command line against the launcher's property and mounted MSI.
static D install_option(D session, W *key) {
    W *eq = key;
    while (*eq && *eq != '=')
        ++eq;
    if (eq == key || !*eq || (eq[1] != '0' && eq[1] != '1') || eq[2])
        return 1639;
    *eq = 0;
    D status = MsiSetPropertyW(session, L"TARGETDIR", L"C:\\Inchiki");
    if (!status)
        status = MsiSetPropertyW(session, key, eq + 1);
    return status ? status : MsiDoActionW(session, L"INSTALL");
}

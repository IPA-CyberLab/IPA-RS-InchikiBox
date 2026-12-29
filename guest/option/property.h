// A separate, installer-only service image. The broker checked the
// mounted MSI and the complete string. Validate the bounded, terminated
// copy again before setting any property in the session.
static D install_option(D session, W *arg) {
    W *key[2], *value[2];
    D count = 0;
    for (;;) {
        if (count == 2)
            return 1639;
        key[count] = arg;
        D n = 0;
        while (arg[n] && arg[n] != '=') {
            W c = arg[n];
            if (n == 72 || (c != '_' && (c < 'A' || c > 'Z') && (!n || c < '0' || c > '9')))
                return 1639;
            ++n;
        }
        if (!n || !arg[n] || (arg[n + 1] != '0' && arg[n + 1] != '1'))
            return 1639;
        arg[n] = 0;
        if (count) {
            D i = 0;
            while (arg[i] && arg[i] == key[0][i])
                ++i;
            if (arg[i] == key[0][i])
                return 1639;
        }
        value[count++] = arg + n + 1;
        arg += n + 2;
        if (!*arg)
            break;
        if (*arg != ' ')
            return 1639;
        *arg++ = 0;
    }
    D status = MsiSetPropertyW(session, L"TARGETDIR", L"C:\\Inchiki");
    for (D i = 0; !status && i < count; ++i)
        status = MsiSetPropertyW(session, key[i], value[i]);
    return status ? status : MsiDoActionW(session, L"INSTALL");
}

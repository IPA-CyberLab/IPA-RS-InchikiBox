// ValidateProductID is a property action. The specified outcome of an
// invalid or absent entry is an unset ProductID, not an installation
// failure. No machine data, previous installation or licensing source.
static u32 msi_validate_product_id(MsiSession *s) {
    if (msi_get(s, MSI_LITERAL("ProductID")).n)
        return 0;
    MsiText mask = msi_get(s, MSI_LITERAL("PIDTemplate"));
    MsiText key = msi_get(s, MSI_LITERAL("PIDKEY"));
    if (!mask.n || !key.n)
        return 0;
    unsigned at = 0, used = 0, previous = 0, bracket = 0;
    for (unsigned i = 0; i < mask.n; i++) {
        unsigned code = mask.s[i];
        if (used >= MsiStringMax)
            return 234;
        if (code == '@' || code == '{' || code == '}')
            return 50; // random suffixes and display styles are unsupported
        if (code == '<' || code == '>') {
            if ((code == '<' && bracket) || (code == '>' && bracket != 1))
                return 13;
            bracket++;
            msi.scratch[used++] = '-';
            previous = 0;
            continue;
        }
        int terminator = code == '=';
        if (terminator) {
            if (previous != '#' && previous != '%' && previous != '^' && previous != 96)
                return 13;
            code = previous;
        }
        unsigned ch = code;
        int digit = code == '#' || code == '%';
        if (digit || code == '&' || code == '^' || code == '?' || code == 96) {
            if (at == key.n)
                return 0;
            ch = key.s[at++];
            if (digit && (ch < '0' || ch > '9'))
                return 0;
        }
        msi.scratch[used++] = ch;
        if (terminator) {
            if (used == MsiStringMax)
                return 234;
            msi.scratch[used++] = '-';
        }
        previous = terminator ? 0 : code;
    }
    if (bracket == 1)
        return 13;
    return at == key.n ? msi_assign(s, MSI_LITERAL("ProductID"), (MsiText){msi.scratch, used}) : 0;
}

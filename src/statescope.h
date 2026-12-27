#pragma once
// A public association chosen by the trusted launcher. The separator
// belongs to the on-disk metadata and is never used to resolve a path.
enum { ScopeLabel = 31, ScopeBytes = 2 * ScopeLabel + 2 };
static int valid_scope(const char *scope) {
    unsigned used = 0;
    int session = 0, dash = 0;
    for (;; scope++) {
        char c = *scope;
        if (!c || c == '/') {
            if (!used || dash)
                return 0;
            if (!c)
                return session;
            if (session)
                return 0;
            used = 0;
            session = 1;
            continue;
        }
        dash = c == '-';
        if ((dash && !used) || used == ScopeLabel ||
            (!dash && !(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9')))
            return 0;
        used++;
    }
}

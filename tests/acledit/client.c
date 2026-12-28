#include "../aclcall/api.h"
static void denied(void) {
    CHECK(SetNamedSecurityInfoW(FILEB, 1, 1, 0, 0, 0, 0) == 50, 55);
}
static void change(D i) {
    const W *path = i == 2 ? FILED : FILEB;
    if (i == 1)
        inspect(path, 1);
    change_acl(path, i == 1 ? 0 : empty);
    inspect(path, i != 1);
}
#include "../useredit/runner.h"

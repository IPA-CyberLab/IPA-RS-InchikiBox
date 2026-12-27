#include "../argvfirst/api.h"
void start(void) {
    observe(L"p \"a b\" \"\" c");
    observe(L"p a\" b\"c d");
    observe(L"p ab\"\"cd ef");
    observe(L"p \"a\"\"b\" c");
    observe(L"p \"\"\" x");
    observe(L"p a\"\"\"b\"c d");
    observe(L"p \"\"\"\" q");
    done();
}

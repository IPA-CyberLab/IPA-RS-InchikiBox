// The second runtime instance must find the association without writing
// any registration. A different session should fail before finding a file.
#include "../assocwide/docs.h"
static W target[260];
void start(void) {
    U initial = handles();
    CHECK((Word)FindExecutableW(FULL_PATH, 0, target) > 32, 41);
    CHECK(equal(target, REGISTERED), 42);
    report_document(initial);
}

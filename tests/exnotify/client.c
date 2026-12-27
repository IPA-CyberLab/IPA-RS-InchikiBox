#include "../exwrite/api.h"
void start(void) {
    begin(1);
    issued(WriteFile(file, "abc", 3, 0, &put));
    result(&put, 0);
    note(WaitForSingleObject(file, 0));
    note(WaitForSingleObject(file, 0));
    issued(ReadFile(file, data, 3, 0, &get));
    result(&get, 1);
    note(WaitForSingleObject(file, 0));
    note(data[1]);
    location();
    done();
}

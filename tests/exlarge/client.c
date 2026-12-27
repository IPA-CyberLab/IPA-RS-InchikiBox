#include "../exwrite/api.h"
enum { Length = 16513 };
static unsigned char output[Length], input[Length];
void start(void) {
    begin(1);
    for (U i = 0; i < Length; i++)
        output[i] = (unsigned char)((i * 79) ^ (i >> 5));
    CHECK(WriteFileEx(file, output, Length, &put, completed), 50);
    drain(1);
    location();
    CHECK(ReadFileEx(file, input, Length, &get, completed), 51);
    drain(2);
    U sum = 0;
    for (U i = 0; i < Length; i++) {
        CHECK(output[i] == input[i], 52);
        sum += input[i];
    }
    note(sum);
    location();
    done();
}

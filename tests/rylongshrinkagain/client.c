#include "../ryresize/api.h"
void start(void) {
    static const U lengths[] = {8193,8192,8191,4097,4096,4095,720,624,512,256,17,1,0,1,512,728,729,0};
    sizes(ROOT u"\\worksheet.xlsx", lengths, sizeof lengths / sizeof lengths[0], 1);
}

#include "../ryresize/api.h"
void start(void) {
    static const U lengths[] = {800,1,2,10,0,2,8,0,128,256,512,512,513};
    sizes(ROOT u"\\worksheet.xlsx", lengths, sizeof lengths / sizeof lengths[0], 0);
}

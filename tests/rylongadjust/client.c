#include "../ryresize/api.h"
void start(void) {
    static const U lengths[] = {8,16,256,257,8,0,16,0,624,625,626,0,33};
    sizes(ROOT u"\\worksheet.xlsx", lengths, sizeof lengths / sizeof lengths[0], 0);
}

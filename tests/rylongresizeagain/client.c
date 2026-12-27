#include "../ryresize/api.h"
void start(void) {
    static const U lengths[] = {0,1,8,9,608,616,624,632,640,641,720,728,736,744,745,4095,4097,8192,8193};
    sizes(ROOT u"\\worksheet.xlsx", lengths, sizeof lengths / sizeof lengths[0], 1);
}

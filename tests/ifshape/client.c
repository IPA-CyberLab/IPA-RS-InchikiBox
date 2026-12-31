// Only query the interface for 127.0.0.1. Do not enumerate devices or
// transmit traffic. No identifier, address, name or statistic is printed.
#include "../pathslots/output.h"
#include "../ifmeter/rows.h"
API D GetBestInterface(D, D *);
static struct {
    Q guard;
    Interface row;
    Q end;
} buf;
static W alias[257];
static void test(D index, Q luid, unsigned mode) {
    Interface *p = &buf.row;
    buf.guard = buf.end = 0x9182736455aaULL;
    p->index = luid ? 0 : index;
    p->luid = luid;
    unsigned char guid[16];
    D result = mode == 1 ? GetIfEntry2(p) : GetIfEntry2Ex(mode, p);
    if (pos)
        append("/");
    number(result);
    append(",");
    number(buf.guard == 0x9182736455aaULL && buf.end == buf.guard);
    if (result) {
        append(",0,0,0,0,0,0,0,0");
        return;
    }
    D current;
    append(",");
    number(index == p->index && p->luid && (!luid || p->luid == luid));
    append(",");
    number(p->type == 24 && p->access == 1 && !p->direction && p->mtu > 0);
    append(",");
    number(p->oper == 1 && p->admin == 1);
    append(",");
    number(!p->length && p->description[0] && p->alias[0]);
    append(",");
    number(!ConvertInterfaceLuidToIndex(&p->luid, &current) && current == p->index);
    int same = !ConvertInterfaceLuidToGuid(&p->luid, guid);
    for (D i = 0; same && i < 16; ++i)
        same = p->guid[i] == guid[i];
    append(",");
    number(same);
    same = !ConvertInterfaceLuidToAlias(&p->luid, alias, 257);
    for (D i = 0; same && i < 257; ++i) {
        same = p->alias[i] == alias[i];
        if (!alias[i])
            break;
    }
    append(",");
    number(same);
    append(",");
    number(p->medium == 17);
}
void start(void) {
    D index = 0;
    CHECK(!GetBestInterface(0x0100007f, &index) && index, 1);
    test(index, 0, 1);
    Q luid = buf.row.luid;
    test(index, luid, 0);
    test(index, luid, 2);
    finish(0);
}

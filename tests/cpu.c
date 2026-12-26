#include "../src/linux.h"
static _Noreturn void fail(const char *s,u64 x) {
    (void)s; (void)x; quit(254);
}
#include "../src/memory.h"
#include "../src/flags.h"
#include "../src/arm.h"
#include "../src/x64.h"
#define CHECK(x) do { if(!(x)) quit(__LINE__); } while(0)
void boot(void) {
    base=0x10000;
    permissions[0]=R|X;
    arm=1;
    for(unsigned nz=0;nz<2;nz++) for(unsigned value=0;value<2;value++) {
        pc=fault_pc=base;
        reg[0]=value;
        encode(image,4,0x34000040|(nz<<24)); // cb[z/nz] w0, +8
        step_arm();
        CHECK(pc==base+(nz==value?8:4));
    }
    pc=base; reg[8]=3; reg[22]=0;
    encode(image,4,0x0b160116); // add w22,w8,w22
    step_arm();
    CHECK(reg[22]==3);
    CHECK(arithmetic(0,1,4,1,1)==0xffffffff && !carry && negative);
    CHECK(arithmetic(0x7fffffff,1,4,0,1)==0x80000000 && overflow);
    arm=0;
    CHECK(arithmetic(0,1,4,1,1)==0xffffffff && carry && negative);
    CHECK(arithmetic(255,1,1,0,1)==0 && zero && carry && parity);
    pc=base; reg[0]=~0ul;
    encode(image,2,0xc031); // xor eax,eax
    step_x64();
    CHECK(!reg[0] && zero && !carry && !overflow);
    quit(0);
}

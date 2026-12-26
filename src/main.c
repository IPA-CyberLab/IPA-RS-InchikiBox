#include "linux.h"
#include "broker.h"
#include "memory.h"
#include "pe.h"
#include "flags.h"
#include "arm.h"
#include "x64.h"
#include "win32.h"

static _Noreturn void fail(const char *s,u64 x) {
    say("inchiki: "); say(s); say(" "); hex(x);
    if(fault_pc) { say(arm?" ARM64 pc=":" AMD64 pc="); hex(fault_pc); }
    say("\n"); quit(255);
}
void *memset(void *p,int c,u64 n) {
    for(u64 i=0;i<n;i++) ((u8 *)p)[i]=c;
    return p;
}
void *memcpy(void *p,const void *q,u64 n) {
    for(u64 i=0;i<n;i++) ((u8 *)p)[i]=((const u8 *)q)[i];
    return p;
}
void boot(long *args) {
    if(args[0]!=2) fail("usage: inchiki program.exe",0);
    long fd=call(OpenAt,-100,args[2],0);
    if(fd<3) fail("open PE",-fd);
    while(length<sizeof file) {
        long n=transfer(Read,fd,file+length,sizeof file-length);
        if(n<0) fail("read PE",-n);
        if(!n) break;
        length+=n;
    }
    call(Close,fd,0,0);
    if(length>Capacity) fail("PE too large",length);
    isolate();
    load_pe();
    for(unsigned steps=0;steps<1000000;steps++) {
        fault_pc=pc;
        if(pc-GATE<64) gateway();
        else if(arm) step_arm();
        else step_x64();
    }
    fail("instruction limit",pc);
}

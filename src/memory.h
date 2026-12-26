// All addresses in the CPU and loader are guest integers.
enum { R=1, W=2, X=4, Page=4096, Capacity=2*1024*1024, StackSize=65536 };
#define STACK 0x700000000000ul
#define GATE  0x710000000000ul
static u8 image[Capacity], stack[StackSize], permissions[Capacity/Page];
static u64 base, pc, fault_pc, reg[32];
static int arm;
static u64 decode(const u8 *p, unsigned n) {
    u64 x=0;
    for(unsigned i=0;i<n;i++) x|=(u64)p[i]<<(8*i);
    return x;
}
static void encode(u8 *p,unsigned n,u64 x) {
    for(unsigned i=0;i<n;i++) p[i]=x>>(8*i);
}
static u8 *access_at(u64 addr,u64 n,int mode) {
    u64 off=addr-STACK;
    if(mode!=X && off<StackSize && n<=StackSize-off) return stack+off;
    off=addr-base;
    if(off<Capacity && n && n<=Capacity-off) {
        for(u64 i=off/Page;i<=(off+n-1)/Page;i++)
            if(!(permissions[i]&mode)) fail("page permission",addr);
        return image+off;
    }
    fail("guest address",addr);
}
static u64 load(u64 a,unsigned n) { return decode(access_at(a,n,R),n); }
static void save(u64 a,unsigned n,u64 v) { encode(access_at(a,n,W),n,v); }
static u64 sext(u64 x,unsigned bits) {
    u64 sign=1ul<<(bits-1);
    return ((x & (2*sign-1))^sign)-sign;
}

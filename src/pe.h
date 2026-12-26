static u8 file[Capacity+1];
static u64 length;
static u64 field(u64 pos,unsigned bytes) {
    if(pos>length || bytes>length-pos) fail("truncated PE",pos);
    return decode(file+pos,bytes);
}
static u64 dir[16], size[16];
static u64 rva(u64 offset,unsigned bytes) {
    if(offset>=Capacity) fail("invalid RVA",offset);
    return load(base+offset,bytes);
}
static int matches(u64 at,const char *s,int fold) {
    for(;;at++,s++) {
        int c=rva(at,1);
        if(fold && c>='A' && c<='Z') c+=32;
        if(c!=*s) return 0;
        if(!c) return 1;
    }
}
static const char *names[]={"GetStdHandle","ReadFile","WriteFile","ExitProcess"};
static unsigned imports;
static void bind_imports(void) {
    if(!size[1] && !size[12]) return;
    // One descriptor followed by an all-zero terminator. No bound imports.
    u64 d=dir[1], iat=dir[12];
    if(size[1]!=40 || size[12]<16 || size[12]>4096 || size[12]%8 ||
       rva(d+4,8) || !rva(d,4) || rva(d+16,4)!=iat)
        fail("import directory",d);
    for(unsigned i=20;i<40;i+=4) if(rva(d+i,4)) fail("import terminator",d+i);
    if(!matches(rva(d+12,4),"kernel32.dll",1)) fail("unsupported DLL",rva(d+12,4));
    u64 lookup=rva(d,4);
    u8 ids[512];
    for(unsigned i=0;i<size[12];i+=8) {
        u64 name=rva(lookup+i,8);
        if(name!=rva(iat+i,8) || (!name)!=(i+8==size[12]))
            fail("invalid thunk",iat+i);
        if(!name) break;
        if(name>=Capacity-2) fail("ordinal or invalid import",name);
        unsigned j=0;
        while(j<4 && !matches(name+2,names[j],0)) j++;
        if(j==4) {
            say("unsupported import ");
            for(unsigned k=0;k<64;k++) {
                char c=rva(name+2+k,1);
                if(c<32 || c>126) break;
                char s[]={c,0}; say(s);
            }
            fail("name RVA",name);
        }
        imports|=1u<<j;
        ids[i/8]=j;
    }
    for(unsigned i=0;i+8<size[12];i+=8)
        encode(image+iat+i,8,GATE+ids[i/8]*16);
}
static void relocations(void) {
    // Always mapped at preferred VA. Validate ABSOLUTE padding and DIR64.
    u64 end=dir[5]+size[5];
    for(u64 d=dir[5];d<end;) {
        if(end-d<8) fail("short relocation",d);
        u64 page=rva(d,4), n=rva(d+4,4);
        if(page%Page || n<8 || n%4 || n>end-d) fail("relocation block",d);
        for(unsigned i=8;i<n;i+=2) {
            u64 item=rva(d+i,2);
            if(!(item>>12)) continue;
            if(item>>12!=10) fail("unsupported relocation",item);
            rva(page+(item&4095),8);
        }
        d+=n;
    }
}
static void load_pe(void) {
    u64 h=field(60,4), o=h+24;
    if(field(0,2)!=0x5a4d || h<64 || field(h,4)!=0x4550) fail("PE signature",h);
    unsigned machine=field(h+4,2), count=field(h+6,2);
    arm=machine==0xaa64;
    if(machine==0xa641 || machine==0xa64e) fail(machine==0xa641?"unsupported ARM64EC":"unsupported ARM64X",machine);
    if(!arm && machine!=0x8664) fail("unsupported Machine",machine);
    if((field(h+22,2)&0x2002)!=2 || !count || count>96 || field(h+20,2)!=240 ||
       field(o,2)!=0x20b || field(o+68,2)!=3 || field(o+108,4)!=16)
        fail("expected PE32+ console EXE",o);
    base=field(o+24,8);
    u64 headers=field(o+60,4), extent=field(o+56,4), section=o+240;
    if(!base || base%65536 || base>STACK-Capacity || extent>Capacity ||
       field(o+32,4)!=Page || field(o+36,4)!=512 || headers%512 ||
       headers>length || headers>extent || headers<section+40*count)
        fail("image layout",base);
    for(unsigned i=0;i<headers;i++) image[i]=file[i];
    u64 next=(headers+4095)&~4095ul, raw_end=headers;
    for(unsigned i=0;i<next/Page;i++) permissions[i]=R;
    for(unsigned i=0;i<count;i++,section+=40) {
        u64 va=field(section+12,4), mem=field(section+8,4);
        u64 raw=field(section+20,4), n=field(section+16,4), flags=field(section+36,4);
        if(n>mem) mem=n;
        if(!mem || va!=next || va+mem>extent || n%512 ||
           (n && (raw%512 || raw<raw_end || raw+n>length))) fail("section bounds",va);
        unsigned mode=R | ((flags>>30)&2) | ((flags>>27)&4);
        if(!(flags&0x40000000) || mode==7) fail("section protection",flags);
        next=(va+mem+4095)&~4095ul;
        for(u64 j=va/Page;j<next/Page;j++) permissions[j]=mode;
        for(u64 j=0;j<n;j++) image[va+j]=file[raw+j];
        if(n) raw_end=raw+n;
    }
    if(next!=extent) fail("SizeOfImage",extent);
    for(unsigned i=0;i<16;i++) {
        dir[i]=field(o+112+8*i,4); size[i]=field(o+116+8*i,4);
        if(!dir[i] && !size[i]) continue;
        if(i!=1 && i!=5 && i!=12) fail("unsupported directory",i);
        if(dir[i]<headers || !size[i] || dir[i]+size[i]>extent) fail("directory bounds",i);
        access_at(base+dir[i],size[i],R);
    }
    relocations();
    bind_imports();
    pc=base+field(o+16,4);
    access_at(pc,1,X);
    reg[arm?31:4]=STACK+StackSize-(arm?0:40);
}

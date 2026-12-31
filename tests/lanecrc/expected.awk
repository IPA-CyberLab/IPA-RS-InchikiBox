# MSB-first polynomial division, feeding each byte least significant bit
# first. In this representation bit 31 is the next bit to emit.
{ for(j=1;j<=NF;j++) bytes[count++]=$j+0 }
function update(c,b,    i,feedback,p,bit,n) {
    for(i=0;i<8;i++){
        feedback=(c>=2147483648)!=(b%2)
        b=int(b/2)
        c=2*(c%2147483648)
        if(feedback) {
            p=517762881 # 0x1edc6f41
            bit=1
            while(p){
                if(p%2) c+=(int(c/bit)%2 ? -bit : bit)
                p=int(p/2)
                bit*=2
            }
        }
    }
    return c
}
function emit(c,   i,j,n) {
    for(i=0;i<4;i++) {
        n=0
        for(j=0;j<8;j++) {
            n=2*n+c%2
            c=int(c/2)
        }
        out[3-i]=n
    }
    for(i=0;i<4;i++) printf "%02x",out[i]
}
function running(seed,width,   i) {
    for(i=0;i<32;i++) {
        seed=update(seed,bytes[base+i])
        if((i+1)%width==0) emit(seed)
    }
}
END {
    if(count!=256) exit 1
    for(base=0;base<count;base+=32){
        running(0,1)
        running(4294967295,1)
        running(0,2)
        running(0,4)
        running(4294967295,8)
    }
    print ""
}

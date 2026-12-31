# Two 16-byte inputs per group. Select entire lanes as raw bytes.
{ for(j=1;j<=NF;j++) bytes[count++]=$j+0 }
function select_lanes(width,mode,   i,end,a,b,take) {
    for(i=0;i<16;i++) {
        end=base+(int(i/width)+1)*width-1
        a=(bytes[end]>=128)
        b=(bytes[end+16]>=128)
        if(mode==-2) take=(a!=b)
        else if(mode==-1) take=a
        else take=int(mode/(2^int(i/width)))%2
        printf "%02x",bytes[base+16*take+i]
    }
}
function compare_blocks(win,block,   i,k,d,total) {
    for(i=0;i<8;i++) {
        total=0
        for(k=0;k<4;k++) {
            d=bytes[base+win+i+k]-bytes[base+block+k]
            total+=d<0?-d:d
        }
        printf "%02x%02x",total%256,int(total/256)
    }
}
END {
    if(count!=256) exit 1
    for(base=0;base<count;base+=32) {
        select_lanes(4,5)
        select_lanes(4,6)
        select_lanes(8,1)
        select_lanes(8,2)
        select_lanes(2,85)
        select_lanes(2,170)
        select_lanes(2,129)
        select_lanes(2,60)
        for(which=-2;which<0;which++) {
            select_lanes(1,which)
            select_lanes(4,which)
            select_lanes(8,which)
        }
        for(w=0;w<=4;w+=4)
            for(b=16;b<=28;b+=4)
                compare_blocks(w,b)
        compare_blocks(4,8)
    }
    print ""
}

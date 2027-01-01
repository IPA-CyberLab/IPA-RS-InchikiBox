# Independent scan of each IBF1 glyph. Map every destination pixel to
# its nearest source column and find the horizontal extent of the ink.
function ieee(n,   power,exp2) {
    if (integer || !n) return n
    power=1; exp2=127
    while (2*power<=n) {power*=2;exp2++}
    return (exp2+(n-power)/power)*8388608
}
function measure(c,w,h,bold,italic,   advance,x,y,sx,sy,left,end,ink) {
    if (!natural[c]) c=63
    advance = natural[c]==8 ? int((w+1)/2) : w
    left=advance;end=0
    for(y=0;y<h;y++) {
        sy=int((y+.5)*16/h)
        for(x=0;x<advance;x++){
            sx=int((x+.5)*natural[c]/advance)
            if (italic) sx-=int((15-sy)/5)
            ink=bit[c,sy,sx] || (bold && bit[c,sy,sx-1])
            if(ink) {
                if(x<left)left=x
                if(x>=end)end=x+1
            }
        }
    }
    if(!end)left=0
    printf "%.0f %.0f %.0f\n",ieee(left),ieee(end-left),ieee(advance-end)
}
function group(w,h,bold,italic) {
    integer=0; run(w,h,bold,italic)
    integer=1; run(w,h,bold,italic)
}
function run(w,h,bold,italic,   c) {
    for(c=32;c<=126;c++)measure(c,w,h,bold,italic)
    measure(26085,w,h,bold,italic)
    measure(26412,w,h,bold,italic)
    measure(63,w,h,bold,italic)
}
{
    for(k=1;k<=NF;k++) {
        if(++position<=8)continue
        n=(position-9)%38
        data[n]=$k+0
        if(n!=37)continue
        code=data[0]+256*data[1]+65536*data[2]+16777216*data[3]
        if((code<32 || code>126) && code!=26085 && code!=26412)continue
        natural[code]=data[4]
        for(row=0;row<16;row++)for(col=0;col<natural[code];col++)
            bit[code,row,col]=int(data[6+row*2+int(col/8)]/2^(col%8))%2
    }
}
END {
    if(natural[63]!=8 || natural[26085]!=16 || natural[26412]!=16)exit 1
    group(16,16,0,0)
    group(1,1,0,0)
    group(17,17,0,1)
    group(20,32,1,0)
    group(64,64,0,0)
    group(24,24,0,0)
}

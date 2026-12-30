# Each result is exactly 16 bytes. Indices are byte offsets in the
# original 32-byte input. A negative offset produces a zero dword.
{ for(i=1;i<=NF;i++) bytes[count++]=$i+0 }
function copybyte(at) {printf "%02x",bytes[base+at]}
function signed_slot(src,width,to,  j,neg) {
    neg=bytes[base+src+width-1]>=128
    for(j=0;j<width;j++) copybyte(src+j)
    for(;j<8;j++) printf "%s",(neg && j<to ? "ff":"00")
}
function splice(start,dst,src,n,  j) {
    for(j=0;j<16;j++)
        copybyte(j>=dst && j<dst+n ? src+j-dst : start+j)
}
function dword(src,  j) {
    if(src<0) {printf "00000000";return}
    for(j=0;j<4;j++) copybyte(src+j)
}
function fields(a,b,c,d) {dword(a);dword(b);dword(c);dword(d)}
END {
    if(count!=256) exit 1
    for(base=0;base<256;base+=32) {
        signed_slot(3,1,4); signed_slot(15,1,4)
        signed_slot(0,2,4); signed_slot(10,2,4)
        signed_slot(13,1,8); signed_slot(4,1,8)
        signed_slot(8,2,8); signed_slot(14,2,8)
        signed_slot(4,4,8); signed_slot(12,4,8)
        splice(0,14,26,1); splice(0,2,22,2)
        splice(0,12,20,4); splice(0,0,24,8)
        splice(16,0,13,1); splice(16,10,2,2)
        splice(16,0,12,4); splice(16,8,0,8)
        splice(16,15,0,1); splice(16,6,4,2)
        splice(16,4,0,4); splice(16,0,8,8)
        fields(-1,24,-1,12); fields(-1,4,28,-1)
        fields(16,20,24,8); fields(28,-1,4,-1)
        fields(0,-1,8,4); fields(16,0,24,-1)
    }
    printf "\n"
}

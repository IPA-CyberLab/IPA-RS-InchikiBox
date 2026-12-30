# Scalar little-endian oracle. All arithmetic stays exact in binary64.
{ for (i=1;i<=NF;i++) bytes[count++]=$i+0 }
function get(p,n,sign,  i,v) {
    v=sign && bytes[p+n-1]>=128 ? -1 : 0
    for (i=n-1;i>=0;i--) v=256*v+bytes[p+i]
    return v
}
function emit(v,n,  i) {
    if (v<0) v+=256^n
    for(i=0;i<n;i++) {
        printf "%02x",v%256
        v=int(v/256)
    }
}
function extend(p,a,b,sign,  i,j) {
    for(i=0;i<16/b;i++) {
        for(j=0;j<a;j++) printf "%02x",bytes[p+j]
        for(j=a;j<b;j++) printf "%s",(sign && bytes[p+a-1]>=128 ? "ff" : "00")
        p+=a
    }
}
function clamp(p,n,sign,  i,v,lo,hi) {
    lo=sign ? -(256^n)/2 : 0
    hi=256^n-1+lo
    for(i=0;i<32;i+=2*n) {
        v=get(p+i,2*n,1)
        emit(v>hi ? hi : (v<lo ? lo : v), n)
    }
}
function digit(p,j) {
    return j<4 ? bytes[p+j] : (bytes[p+3]>=128 ? 255 : 0)
}
# Multiply two signed 32-bit integers one byte at a time. For an 8-byte
# product only even lanes participate. Discard carry past the final byte.
function multiply(p,n,  pos,i,j,v) {
    for(pos=p;pos<p+16;pos+=n) {
        v=0
        for(i=0;i<n;i++) {
            for(j=0;j<=i;j++) v+=digit(pos,j)*digit(pos+16,i-j)
            printf "%02x",v%256
            v=int(v/256)
        }
    }
}
function extrema(p,sign,maximum,  i,a,b) {
    for(i=0;i<16;i+=4) {
        a=get(p+i,4,sign); b=get(p+i+16,4,sign)
        emit((a>b)==maximum ? a : b,4)
    }
}
END {
    if(count!=256) exit 1
    for(p=0;p<count;p+=32) {
        for(s=1;s>=0;s--) {
            extend(p,1,2,s); extend(p,1,4,s); extend(p,1,8,s)
            extend(p,2,4,s); extend(p,2,8,s); extend(p,4,8,s)
        }
        clamp(p,2,0); clamp(p,2,1); clamp(p,1,1); clamp(p,1,0)
        multiply(p,4)
        extrema(p,1,0); extrema(p,1,1); extrema(p,0,0); extrema(p,0,1)
        for(j=0;j<=8;j+=8) {
            equal=1
            for(i=p+j;i<p+j+8;i++) if(bytes[i]!=bytes[i+16]) equal=0
            for(i=0;i<8;i++) printf "%s",equal ? "ff" : "00"
        }
        multiply(p,8)
    }
    printf "\n"
}

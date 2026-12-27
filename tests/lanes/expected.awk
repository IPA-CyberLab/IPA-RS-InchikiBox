# Byte-oriented scalar oracle. All products fit exactly in 53 bits.
{for (i=1; i<=NF; i++) data[count++] = $i+0}
function emit(value, width,   i, base) {
    base=256^width
    value=((value % base) + base) % base
    for (i=0; i<width; i++) {
        printf "%02x", value % 256
        value=int(value/256)
    }
}
function signed_at(p, width,   i, v) {
    v=0
    for (i=width-1; i>=0; i--) v=256*v + data[p+i]
    return data[p+width-1]>=128 ? v-256^width : v
}
function clip(v) {
    return v < -32768 ? -32768 : v > 32767 ? 32767 : v
}
function horizontal(start, width, subtract, sat,   p, a, b, sum) {
    for (p=start; p<start+32; p+=2*width) {
        a=signed_at(p,width)
        b=signed_at(p+width,width)
        sum=subtract ? a-b : a+b
        emit(sat ? clip(sum) : sum, width)
    }
}
function floor_int(x) {
    return int(x) - (x<int(x))
}
END {
    if (count!=256) exit 1
    split("0 7 15 16 17 31 32 255",shifts)
    for (a=0; a<count; a+=32) {
        b=a+16
        for (j=0; j<16; j++) {
            indexByte=data[b+j]
            emit(indexByte<128 ? data[a+indexByte%16] : 0,1)
        }
        horizontal(a,2,0,0)
        horizontal(a,4,0,0)
        horizontal(a,2,0,1)
        for (j=0; j<16; j+=2) {
            x=data[a+j]*signed_at(b+j,1)
            y=data[a+j+1]*signed_at(b+j+1,1)
            emit(clip(x+y),2)
        }
        horizontal(a,2,1,0)
        horizontal(a,4,1,0)
        horizontal(a,2,1,1)
        for (w=1; w<=4; w*=2)
            for (j=0; j<16; j+=w) {
                x=signed_at(a+j,w)
                y=signed_at(b+j,w)
                emit(x*((y>0)-(y<0)),w)
            }
        for (j=0; j<16; j+=2) {
            x=signed_at(a+j,2)*signed_at(b+j,2)
            emit(floor_int(x/32768+0.5),2)
        }
        for (w=1; w<=4; w*=2)
            for (j=0; j<16; j+=w) {
                x=signed_at(b+j,w)
                emit(x<0 ? -x : x,w)
            }
        for (k=1; k<=8; k++)
            for (j=0; j<16; j++) {
                n=j+shifts[k]
                emit(n<16 ? data[b+n] : n<32 ? data[a+n-16] : 0,1)
            }
    }
    printf "\n"
}

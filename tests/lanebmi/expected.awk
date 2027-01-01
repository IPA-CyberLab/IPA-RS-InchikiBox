# The reference never converts a vector element to a large awk number.
# Use separate bits for permutations and a base-256 product for MULX.
function setbit(slot, offset, i) {
    out[slot*16 + offset + int(i/8)] += power2[i%8]
}
function lane(origin, pos, n, slot,    i,j,at,first,len,bits,k,packed,low,d,sum,carry) {
    at = origin + pos
    bits = n * 8
    first = src[at+16]
    len = src[at+17]
    k = first % bits
    for (i=0; i<bits; ++i) {
        x[i] = int(src[at+int(i/8)]/power2[i%8]) % 2
        y[i] = int(src[at+16+int(i/8)]/power2[i%8]) % 2
    }
    packed = 0
    low = bits
    for (i=0; i<bits; ++i) {
        if (!x[i]) continue
        if (low == bits) low = i
        if (!y[i]) setbit(slot,pos,i)
        if (i >= first && i-first < len) setbit(slot+1,pos,i-first)
        if (i < first) setbit(slot+2,pos,i)
        if (y[packed]) setbit(slot+3,pos,i)
        if (y[i]) setbit(slot+4,pos,packed)
        ++packed
        setbit(slot+5,pos,(i+bits-13)%bits)
        if (i+k < bits) setbit(slot+6,pos,i+k)
        if (i >= k) {
            setbit(slot+7,pos,i-k)
            setbit(slot+8,pos,i-k)
        }
    }
    if (x[bits-1])
        for (i=bits-k; i<bits; ++i) setbit(slot+8,pos,i)
    carry = 0
    for (d=0; d<2*n; ++d) {
        sum = carry
        for (j=0; j<n; ++j)
            if (d>=j && d-j<n) sum += src[at+j]*src[at+16+d-j]
        out[(slot+9+int(d/n))*16+pos+(d%n)] = sum % 256
        carry = int(sum/256)
    }
    if (n == 4) {
        for (i=0; i<32; ++i) {
            if (pos == 0 && i == low) setbit(22,pos,i)
            if (pos == 4 && i > low && x[i]) setbit(22,pos,i)
            if (pos == 8 && i <= low) setbit(22,pos,i)
        }
        if (pos == 12) out[364] = low
    }
}
BEGIN { for (i=0; i<8; ++i) power2[i] = 2^i }
{ for (i=1; i<=NF; ++i) src[count++] = $i+0 }
END {
    if (count != 256) exit 1
    for (base=0; base<count; base+=32) {
        for (i=0; i<368; ++i) out[i] = 0
        for (off=0; off<16; off+=8) lane(base,off,8,0)
        for (off=0; off<16; off+=4) lane(base,off,4,11)
        for (i=0; i<368; ++i) printf "%02x", out[i]
    }
    print ""
}

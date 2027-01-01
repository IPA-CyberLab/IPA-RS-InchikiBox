# Each cell is one bit. Find shifted-out ones or a change of sign
# before shifting, then propagate a rounding carry from the low end.
function shifted(start, bits, mode,    i,j,k,sgn,fill,above,limit,roundup,bit,byte) {
    k = src[start+16]
    if (k >= 128) k -= 256
    sgn = mode % 2 == 0
    for (i=0; i<bits; ++i)
        input[i] = int(src[start+int(i/8)] / power2[i%8]) % 2
    fill = sgn && input[bits-1]
    above = 0
    if (mode >= 4 && k > 0) {
        if (k >= bits) {
            for (i=0; i<bits; ++i)
                if (input[i]) above = 1
        } else {
            limit = bits-k-sgn
            for (i=limit; i<bits; ++i)
                if (input[i] != fill) above = 1
        }
    }
    roundup = k<0 && int(mode/2)%2 && (k < -bits ? fill : input[-k-1])
    for (i=0; i<bits; i+=8) {
        byte = 0
        for (j=i; j<i+8; ++j) {
            if (above) bit = (sgn && j==bits-1) ? fill : !fill
            else if (j<k) bit = 0
            else if (j-k>=bits) bit = fill
            else bit = input[j-k]
            bit += roundup
            roundup = bit >= 2
            if (bit % 2) byte += power2[j%8]
        }
        printf "%02x", byte
    }
}
BEGIN {
    split("1 1 1 1 1 1 1 1 2 2 2 2 4 4 4 4 8 8 8 8 1 8 1", widths)
    split("0 1 2 3 4 5 6 7 0 1 6 7 2 3 4 5 0 1 6 7 4 7 1", modes)
    for (i=0; i<8; i++) power2[i] = 2^i
}
{ for (i=1; i<=NF; ++i) src[count++] = $i+0 }
END {
    if (count != 256) exit 1
    for (base=0; base<count; base+=32) {
        for (slot=1; slot<=23; ++slot) {
            span = slot<=20 ? 16 : slot==21 ? 1 : 8
            for (pos=0; pos<span; pos+=widths[slot])
                shifted(base+pos, 8*widths[slot], modes[slot])
            while (pos++ < 16) printf "00"
        }
    }
    print ""
}

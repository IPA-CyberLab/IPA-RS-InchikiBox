# Scalar reference. Round normalized opacity directly, without using the
# multiply-and-shift shortcut or the vectorization found in the guest.
{
    for (i = 1; i <= NF; i++) {
        if ($i !~ /^[0-9]+$/ || $i > 255) exit 2
        sample[n++] = $i
    }
}
END {
    if (n != 771) exit 2
    for (i = 0; i < 257; i++) {
        a = sample[i]
        b = sample[i+257]
        t = sample[i+514]
        out[0,i] = a < b ? a : b
        out[1,i] = a > b ? a : b
        out[2,i] = int((a+b+1)/2)
        out[3,i] = a+b > 255 ? 255 : a+b
        out[4,i] = a > b ? a-b : 0
        out[5,i] = a > b ? a-b : b-a
        out[6,i] = t >= 128 ? a : b
        out[7,i] = int((a*t+b*(255-t))/255 + 0.5)
        out[8,i] = int((77*a+150*b+29*t)/256 + 0.5)
    }
    for (j = 0; j < 9; j++)
        for (i = 0; i < 257; i++)
            printf "%02x", out[j,i]
    print ""
}

# Read the three IB16 glyphs used by the test directly from the font.
# A scene coordinate is mapped back to the center of a source pixel.
function cell(cp,x,y,w,h,heavy,slanted,line,strike,transparent,right,bottom,    i,j,sx,sy,r,c,ink,slip) {
    for (i=0; i<h; i++) {
        r = y+i
        if (r < 0 || r>=144 || r>=bottom) continue
        sy = int((i+.5)*16/h)
        slip = slanted ? int((15-sy)/5) : 0
        for (j=0; j<w; j++) {
            c = x+j
            if (c<0 || c>=192 || c>=right) continue
            sx = int((j+.5)*natural[cp]/w)-slip
            ink = glyph[cp,sy,sx] || (heavy && glyph[cp,sy,sx-1])
            if (line && i==line) ink=1
            if (strike && i==strike) ink=1
            if (ink || !transparent) pixel[r,c]=ink ? 2 : 1
        }
    }
}
function label(x,y,narrow,wide,h) {
    cell(65,x,y,narrow,h,0,0,0,0,0,192,144)
    cell(26085,x+narrow,y,wide,h,0,0,0,0,0,192,144)
    cell(26412,x+narrow+wide,y,wide,h,0,0,0,0,0,192,144)
}
{
    for (k=1; k<=NF; k++) {
        if (++total<=8) continue
        at=(total-9)%38
        bytes[at]=$k+0
        if (at!=37) continue
        code=bytes[0]+bytes[1]*256+bytes[2]*65536+bytes[3]*16777216
        if (code!=65 && code!=26085 && code!=26412) continue
        natural[code]=bytes[4]
        for (y=0; y<16; y++)
            for (x=0; x<natural[code]; x++)
                glyph[code,y,x]=int(bytes[6+2*y+int(x/8)]/(2^(x%8)))%2
    }
}
END {
    if (natural[65]!=8 || natural[26085]!=16 || natural[26412]!=16) exit 1
    label(1,2,8,16,16)
    label(3,22,12,24,24)
    cell(26085,-5,48,20,32,1,0,28,0,0,41,73)
    cell(26412,15,48,20,32,1,0,28,0,0,41,73)
    cell(65,35,48,10,32,1,0,28,0,0,41,73)
    cell(65,55,48,10,32,1,0,28,0,0,117,87)
    cell(26085,65,48,20,32,1,0,28,0,0,117,87)
    cell(26412,85,48,20,32,1,0,28,0,0,117,87)
    cell(65,21,85,9,17,0,1,0,8,1,192,144)
    cell(26085,30,85,17,17,0,1,0,8,1,192,144)
    cell(26412,47,85,17,17,0,1,0,8,1,192,144)
    cell(26085,120,79,64,64,0,0,0,0,0,192,144)
    label(5,113,1,1,1)
    for (y=0; y<144; ++y)
        for (x=0; x<192; ++x)
            printf "%d",pixel[y,x]
}

NR==FNR {map=$0; next}
{
    x=(FNR-1)%320
    y=int((FNR-1)/320)
    arm=(x>=160)!=(left=="aarch64")
    x%=160
    multi=y>=48
    big=multi==arm
    h=big?24:16
    w=big?60:40
    v=multi?y-48-h:y
    cell=(v+(big?22:2))*192+x+(big?3:1)+1
    ink=v>=0 && x<w && v<h && substr(map,cell,1)=="2"
    selection=multi && v>=-1 && v<=h && x<w && !ink
    r=selection?19:!multi&&ink?31:255
    g=selection?67:!multi&&ink?41:255
    b=selection?133:!multi&&ink?54:255
    if (NF!=3 || $1!=r || $2!=g || $3!=b) {
        print "EDIT font mismatch",arm,multi,x,y,$0,r,g,b
        exit 1
    }
}
END { if(FNR!=30720)exit 1 }

# The font map represents IB16 at natural size and with 3:2 scaling.
NR==FNR {map=$0; next}
{
    x=(FNR-1)%320
    y=int((FNR-1)/320)
    arm=(x>=160)!=(left=="aarch64")
    x%=160
    combo=y>=48
    big=combo==arm
    h=big?24:16
    w=big?60:40
    row=int(y/h)
    blank=!combo && row>=2
    selected=!combo && row==1
    u=x-(combo?4:3)
    v=combo?y-52:y%h
    cell=(v+(big?22:2))*192+u+(big?3:1)+1
    ink=!blank && u>=0 && v>=0 && u<w && v<h && substr(map,cell,1)=="2"
    bg=combo && y>=48+h+8
    edge=combo && !bg && (!x || x==159 || y==48 || y==48+h+7)
    arrow=combo && !edge && !bg && x>=142
    dy=y-(48+h/2+2)
    mark=arrow && dy>=0 && dy<4 && x>=147+dy && x<=153-dy
    dark=selected?!ink:0
    r=bg?0:edge||mark?171:arrow?232:dark?21:ink&&!selected?31:255
    g=bg?0:edge||mark?183:arrow?238:dark?84:ink&&!selected?41:255
    b=bg?0:edge||mark?196:arrow?241:dark?134:ink&&!selected?54:255
    if (NF!=3 || $1!=r || $2!=g || $3!=b) {
        print "row font mismatch",arm,combo,x,y,$0,r,g,b
        exit 1
    }
}
END { if(FNR!=30720)exit 1 }

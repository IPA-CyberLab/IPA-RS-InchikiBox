# Compare signed qwords a byte at a time to avoid floating point loss.
{ for(j=1;j<=NF;j++) data[count++]=$j+0 }
function word(x) {
    printf "%02x%02x0000",x%256,int(x/256)
}
function greater(p,q,   i,d) {
    if((data[p+7]>=128)!=(data[q+7]>=128)) return data[p+7]<128
    for(i=7;i>=0;i--) {
        d=data[p+i]-data[q+i]
        if(d) return d>0
    }
    return 0
}
function evaluate(control,l,r,   w,cap,i,x,y,t,method,hit,k,mask,idx,flags,expanded,flip) {
    w=1+control%2
    cap=16/w
    t=256^w
    for(i=0;i<cap;i++) {
        x=data[base+i*w];y=data[base+16+i*w]
        if(w==2) {
            x+=256*data[base+1+i*w]
            y+=256*data[base+17+i*w]
        }
        if(control%4>=2) {
            if(x>=t/2) x-=t
            if(y>=t/2) y-=t
        }
        a[i]=x;b[i]=y
    }
    if(l<0) for(l=0;l<cap && a[l];l++) {}
    if(r<0) for(r=0;r<cap && b[r];r++) {}
    method=int(control/4)%4
    flip=int(control/16)%4
    expanded=control>=64
    mask=0
    idx=cap
    for(i=0;i<cap;i++) {
        hit=0
        if(method==0 && i<r) {
            for(k=0;k<l;k++) if(a[k]==b[i]) hit=1
        } else if(method==1 && i<r) {
            for(k=0;k+1<l;k+=2) if(a[k]<=b[i] && b[i]<=a[k+1]) hit=1
        } else if(method==2) {
            hit=(i>=l && i>=r) || (i<l && i<r && a[i]==b[i])
        } else if(method==3) {
            hit=1
            for(k=i;k<cap && k-i<l;k++) if(k>=r || a[k-i]!=b[k]) hit=0
        }
        if(flip==1 || (flip==3 && i<r)) hit=!hit
        if(hit) {
            mask+=2^i
            if(expanded || idx==cap) idx=i
        }
        if(expanded) for(k=0;k<w;k++) printf "%02x",255*hit
    }
    if(!expanded) {word(mask);word(0);word(0);word(0)}
    flags=(mask!=0)+64*(r<cap)+128*(l<cap)+2048*(mask%2)
    word(idx);word(flags);word(flags);word(control)
}
END {
    if(count!=256) exit 1
    for(base=0;base<count;base+=32) {
        for(m=0;m<2;m++) {
            win=greater(base+8*m,base+16+8*m)
            for(u=0;u<8;u++) printf "%02x",win*255
        }
        evaluate(0,-1,-1)
        evaluate(70,-1,-1)
        evaluate(57,-1,-1)
        evaluate(12,-1,-1)
        evaluate(113,-1,-1)
        evaluate(16,3,12)
        evaluate(39,7,8)
        evaluate(120,16,4)
        evaluate(79,3,8)
        evaluate(9,0,4)
        evaluate(60,16,16)
    }
    print ""
}

# Work on sign, exponent and fraction separately. Every integer in this
# calculation fits the 53 significant bits of the test host's awk number.
{ for(j=1;j<=NF;j++) bytes[count++]=$j+0 }
function raw(pos,n,   k) {
    for(k=0;k<n;k++) printf "%02x",bytes[base+pos+k]
}
function lane(pos,w,dir,flush,   hi,lo,part,k,frac,unit,exponent,inf,bias,sign,e,increase,step,whole,rest) {
    hi=bytes[base+pos+w-1]
    lo=bytes[base+pos+w-2]
    part=(w==4 ? 128 : 16)
    sign=int(hi/128)
    exponent=(hi%128)*(256/part)+int(lo/part)
    frac=lo%part
    for(k=w-3;k>=0;k--) frac=frac*256+bytes[base+pos+k]
    unit=(w==4 ? 2^23 : 2^52)
    bias=(w==4 ? 127 : 1023)
    inf=2*bias+1
    e=exponent-bias
    increase=(sign ? dir==1 : dir==2)
    if(exponent==inf) {
        if(frac && frac<unit/2) {
            invalid=1
            frac+=unit/2
        }
    } else if(!exponent && (!frac || flush)) {
        frac=0
    } else if(e<0) {
        inexact=1
        exponent=(increase || (dir==0 && e==-1 && frac) ? bias : 0)
        frac=0
    } else if(e<(w==4 ? 23 : 52)) {
        step=unit/(2^e)
        whole=int((unit+frac)/step)
        rest=frac%step
        if(rest) {
            inexact=1
            if(increase || (dir==0 && (rest>step/2 || (rest==step/2 && whole%2)))) whole++
            frac=whole*step-unit
            if(frac==unit) {frac=0;exponent++}
        }
    }
    for(k=0;k<w-2;k++) {
        printf "%02x",frac%256
        frac=int(frac/256)
    }
    printf "%02x%02x",frac+(exponent*part)%256,128*sign+int(exponent*part/256)
}
function vector(w,dir,scalar,flush,   pos,k) {
    pos=(w==4 ? 0 : 16)
    invalid=inexact=0
    lane(pos,w,dir,flush)
    if(scalar) raw(16-pos+w,16-w)
    else for(k=w;k<16;k+=w) lane(pos+k,w,dir,flush)
}
END {
    if(count!=256) exit 1
    for(base=0;base<count;base+=32) {
        for(kind=0;kind<4;kind++)
            for(mode=0;mode<4;mode++) vector(kind%2 ? 8 : 4,mode,kind>=2,0)
        for(mode=0;mode<4;mode++) {
            vector(mode%2 ? 8 : 4,mode,mode>=2,0)
            status[mode]=invalid+(mode!=1 && inexact ? 32 : 0)
        }
        vector(4,2,0,1)
        vector(8,1,0,1)
        for(mode=0;mode<4;mode++) printf "%02x000000",status[mode]
    }
    print ""
}

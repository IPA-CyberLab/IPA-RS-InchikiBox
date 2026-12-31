# Exact signed-byte inputs. Neither an FP library nor the interpreter
# participates in calculating the expected pair and dot products.
{ for(j=1;j<=NF;j++) bytes[count++]=$j+0 }
function raw(pos,n,   i) {
    for(i=0;i<n;i++) printf "%02x",bytes[base+pos+i]
}
function integer(n,   i) {
    if(n<0) n+=4294967296
    for(i=0;i<4;i++) {
        printf "%02x",n%256
        n=int(n/256)
    }
}
function pack(a,b,c,d) {
    integer(a); integer(b); integer(c); integer(d)
}
function byte(pos,   x) {
    x=bytes[base+pos]
    return x<128?x:x-256
}
function dot(n,products,outputs,self,   k,t) {
    t=0
    for(k=0;k<n;k++)
        if(int(products/(2^k))%2) t+=x[k]*(self?x[k]:y[k])
    for(k=0;k<4;k++) integer(k<n && int(outputs/(2^k))%2 ? t : 0)
}
END {
    if(count!=256) exit 1
    for(base=0;base<count;base+=32) {
        raw(1,16)
        raw(5,8);raw(5,8)
        raw(0,4);raw(0,4);raw(8,4);raw(8,4)
        raw(20,4);raw(20,4);raw(28,4);raw(28,4)
        for(i=0;i<4;i++) {x[i]=byte(i);y[i]=byte(16+i)}
        pack(x[0]+x[1],x[2]+x[3],y[0]+y[1],y[2]+y[3])
        pack(x[0]-x[1],x[2]-x[3],y[0]-y[1],y[2]-y[3])
        pack(x[0]-y[0],x[1]+y[1],x[2]-y[2],x[3]+y[3])
        pack(x[0]+x[1],x[2]+x[3],x[0]+x[1],x[2]+x[3])
        pack(x[0]+x[1],y[0]+y[1],0,0)
        pack(x[0]-x[1],y[0]-y[1],0,0)
        pack(x[0]-y[0],x[1]+y[1],0,0)
        pack(x[0]-x[1],x[0]-x[1],0,0)
        dot(4,15,15,0)
        dot(4,15,5,0)
        dot(4,9,10,0)
        dot(4,3,8,0)
        dot(4,0,2,0)
        dot(4,15,0,0)
        dot(2,3,3,0)
        dot(2,1,2,0)
        dot(2,2,1,0)
        dot(2,3,3,1)
        dot(2,3,1,0)
    }
    print ""
}

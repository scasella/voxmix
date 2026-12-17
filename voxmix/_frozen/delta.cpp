// DeltaLab. Deterministic integer prediction and full signed residual coding.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <vector>
using u8=uint8_t;using u32=uint32_t;using u64=uint64_t;using i64=int64_t;
#include "field_range.hpp"

namespace {
constexpr int SIDE=16;
struct Shift {
    int dx,dy,dz;
    explicit Shift(int code) {
        if(code<0||code>=162)throw End{};
        int j=(code+40)%162;dz=1+j/81;dy=(j%81)/9-4;dx=j%9-4;
    }
    bool valid(int x,int y,int z,int w,int h)const{
        return z>=dz&&x+dx>=0&&y+dy>=0&&std::min(w,x+SIDE)+dx<=w&&std::min(h,y+SIDE)+dy<=h;
    }
};
// Each 2x2 sum suppresses noise for search only. Pixel values never change.
// First estimate one translation per plane, then charge local exceptions
// against their fixed-width index plus one vector byte in the sparse map.
template<class T>
void findMap(const T* a,int w,int h,int d,u8* out,u8* globals,bool local){
    int pitch=w*h,slots=((w+15)/16)*((h+15)/16)*(d-1);
    int bits=(slots<=256?2:slots<=65536?3:5)*8;
    for(int z=1;z<d;++z){
        auto sad=[&](int key,int x,int y,int endx,int endy,int step){
            Shift v(key);
            const T* p=a+z*pitch+y*w+x;
            const T* q=p-v.dz*pitch+v.dy*w+v.dx;
            i64 total=0;
            for(int row=0;row+1<endy-y;row+=step)
                for(int col=0;col+1<endx-x;col+=step){
                    int i=row*w+col;
                    total+=std::abs(int(p[i])+p[i+1]+p[i+w]+p[i+w+1]
                                   -int(q[i])-q[i+1]-q[i+w]-q[i+w+1]);
                }
            return total;
        };
        int global=0,ncodes=162;
        if(w>=20&&h>=20){
            i64 base=sad(0,4,4,w-4,h-4,4),best=base;
            for(int k=1;k<ncodes&&base>0;k++){
                if(Shift(k).dz>z)continue;
                i64 score=sad(k,4,4,w-4,h-4,4)+base/50;
                if(score<best){best=score;global=k;}
            }
        }
        globals[z-1]=u8(global);
        for(int y=0;y<h;y+=SIDE)for(int x=0;x<w;x+=SIDE){
            int keep=Shift(global).valid(x,y,z,w,h)?global:0;
            if(local){
                int x1=std::min(w,x+SIDE),y1=std::min(h,y+SIDE);
                int ns=((x1-x)/2)*((y1-y)/2);
                i64 base=sad(keep,x,y,x1,y1,2),best=base;
                int which=keep;
                for(int k=0;k<ncodes&&base>0;k++){
                    if(k==keep||!Shift(k).valid(x,y,z,w,h))continue;
                    i64 score=sad(k,x,y,x1,y1,2);
                    if(score<best){best=score;which=k;}
                }
                // First-order bits estimate for reduction in absolute scale.
                // Reject near ties. Final selection uses measured frame bytes.
                if((base-best)*ns*144>base*bits*100)keep=which;
            }
            *out++=u8(keep);
        }
    }
}

// Refit fixed-point least squares on already decoded samples every 256 sites.
// Separate 2D and 3D state. Each sees exactly the same spatial features.
constexpr int F=11,Q=4096;
struct Fit {
    int size,steps=0,a[F]{};
    i64 cov[F][F]{},rhs[F]{};
    explicit Fit(bool z):size(z?F:5){if(z)a[5]=Q/3;}
    int predict(const int* x)const {
        i64 t=0;
        for(int i=0;i<size;i++)t+=i64(x[i])*a[i];
        return int((t+(t>=0?Q/2:-Q/2))/Q);
    }
    void train(const int* x,int y) {
        for(int i=0;i<size;i++){
            rhs[i]+=i64(x[i])*y;
            for(int j=0;j<=i;j++)cov[i][j]+=i64(x[i])*x[j];
        }
        if((++steps&255)!=0)return;
        i64 sum=0;
        for(int i=0;i<size;i++)sum+=cov[i][i];
        i64 ridge=sum/(size*1536)+32;
        for(int pass=0;pass<10;pass++)for(int i=0;i<size;i++){
            i64 numerator=rhs[i]*Q;
            for(int j=0;j<size;j++)if(i!=j)
                numerator-=cov[std::max(i,j)][std::min(i,j)]*a[j];
            a[i]=int(std::clamp<i64>(numerator/(cov[i][i]+ridge),-2*Q,2*Q));
        }
        // Bounded effective history of 4096 observations.
        for(int i=0;i<size;i++){
            rhs[i]=(rhs[i]*15)/16;
            for(int j=0;j<=i;j++)cov[i][j]=(cov[i][j]*15)/16;
        }
    }
};
inline int lg(unsigned v){return 31-__builtin_clz(v);}
inline int bin(int v){
    unsigned t=unsigned(v)+1;int k=lg(t);
    return 2*k+int(k>0&&((t>>(k-1))&1u));
}
struct Counter{
    unsigned short zero=0,total=0;
    void see(unsigned b){
        zero+=!b;++total;
        if(total>=4096){zero=(zero+1)/2;total=(total+1)/2;}
    }
    unsigned blend(unsigned p,unsigned n)const{
        return (zero*32768u+n*p+(total+n)/2)/(total+n);
    }
};
struct Codebook{
    // Unary magnitude prefix followed by binary suffix, with a hierarchical
    // backoff from local activity and predicted intensity to pooled counts.
    Counter global[17]{},rough[36][17]{},tone[36][18][17]{},patch[36][18][4][17]{};
    Counter suffix[17][17][8]{},detail[36][17][17][8]{};
    template<bool D> unsigned process(Range<D>& coder,unsigned u,int roughness,int intensity,int edge,int limit){
        int top=lg(u+1),k=0;
        for(;k<limit;k++){
            auto& g=global[k];auto& l=rough[roughness][k];auto& i=tone[roughness][intensity][k];
            auto& e=patch[roughness][intensity][edge][k];
            unsigned prob=e.blend(i.blend(l.blend(g.blend(16384,1),12),64),128);
            unsigned b=coder.weighted(std::clamp(prob,1u,32767u),32768,top>k);
            g.see(b);l.see(b);i.see(b);e.see(b);
            if(!b)break;
        }
        unsigned node=1;
        for(int j=k-1;j>=0;--j){
            int ix=(node<8)?int(node):0;
            auto& p=suffix[k][j][ix];auto& q=detail[roughness][k][j][ix];
            unsigned prob=q.blend(p.blend(16384,j<k-3?192:8),192);
            unsigned b=coder.weighted(std::clamp(prob,1u,32767u),32768,((u+1)>>j)&1);
            p.see(b);q.see(b);
            node=node*2+b;
        }
        return node-1;
    }
};
struct Bias {
    int n=0,sum=0;
    int value()const{return sum/(n+24);}
    void update(int error){
        sum+=error;
        if(++n>=512){n/=2;sum/=2;}
    }
};
// Modes 0,1,2,3 = spatial, aligned, matched, matched addresses mirrored.
// Decode walks slices then rows, so every referenced plane is complete.
template<bool D,class T>
size_t run(T* a,int w,int h,int d,int mode,const u8* map,u8* stream,size_t capacity,u64* stats){
    if(mode<0||mode>4)throw End{};
    Range<D> coder(stream,capacity);
    std::vector<Codebook> books(1);
    Fit intra(false),inter(true);
    Bias bias[18][9]{};
    constexpr int mx=sizeof(T)==1?255:65535;
    // When the matched sample itself is the better estimator, bypass the
    // correction. The comparison only uses errors already decoded.
    i64 rawLoss=0,fitLoss=0;unsigned history=0;
    int pitch=w*h,nx=(w+SIDE-1)/SIDE,ny=(h+SIDE-1)/SIDE;
    std::vector<unsigned> errors(pitch);
    for(int z=0;z<d;z++){
        bool spatial=z==0||mode==0;
        Fit& model=spatial?intra:inter;
        for(int y=0;y<h;y++){
            for(int x0=0;x0<w;x0+=SIDE){
                int code=(mode<2||!z)?0:map[((z-1)*ny+y/SIDE)*nx+x0/SIDE];
                Shift shift(code);
                if(!spatial&&!shift.valid(x0,y/SIDE*SIDE,z,w,h))throw End{};
                for(int x=x0;x<std::min(w,x0+SIDE);x++){
                    int j=y*w+x,i=z*pitch+j;
                    int l=x?a[i-1]:(y?a[i-w]:0),n=y?a[i-w]:l;
                    int nw=(x&&y)?a[i-w-1]:n,ne=(y&&x+1<w)?a[i-w+1]:n;
                    int ll=x>1?a[i-2]:l,nn=y>1?a[i-2*w]:n;
                    int avg=(l+n+1)/2;
                    int f[F]={l-avg,nw-avg,ne-avg,ll-avg,nn-avg};
                    int ref=avg;
                    if(!spatial){
                        int sx=x+shift.dx,sy=y+shift.dy;
                        if(mode==3)sx=w-1-sx;
                        int at=(z-shift.dz)*pitch+sy*w+sx;
                        ref=a[at];int step=mode==3?-1:1;
                        int rw=(sx-step>=0&&sx-step<w)?a[at-step]:ref;
                        int re=(sx+step>=0&&sx+step<w)?a[at+step]:ref;
                        int rn=sy?a[at-w]:ref,rs=sy+1<h?a[at+w]:ref;
                        int rdiag=sy&&sx-step>=0&&sx-step<w?a[at-w-step]:ref;
                        f[5]=ref-avg;f[6]=rw-l;f[7]=rn-n;f[8]=re-avg;f[9]=rs-avg;f[10]=rdiag-nw;
                    }
                    int prediction=std::clamp(avg+model.predict(f),0,mx);
                    if(!spatial&&x==0&&y==0)prediction=ref;
                    unsigned el=x?errors[j-1]:0,en=y?errors[j-w]:el;
                    unsigned ew=(x&&y)?errors[j-w-1]:en,ee=(y&&x+1<w)?errors[j-w+1]:en;
                    int roughness=bin(int((2*el+2*en+ew+ee+3)/6));
                    int intensity=lg(prediction+1);
                    int grad=std::abs(l-n)+std::abs(nw-ne);
                    int rgrad=spatial?0:std::abs(ref-avg);
                    int edge=(grad>int(el+en)+1)+2*(rgrad>int(el+en)+1);
                    int shape=(l>prediction?2:l<prediction?0:1)*3+(n>prediction?2:n<prediction?0:1);
                    auto& offset=bias[intensity][shape];
                    int fitted=std::clamp(prediction+offset.value(),0,mx);
                    bool direct=!spatial && history>=16 && 10*rawLoss<9*fitLoss;
                    int corrected=direct?ref:fitted;
                    // Full signed innovation, including every low bit.
                    int residual=0;
                    if constexpr(!D)residual=int(a[i])-corrected;
                    unsigned u=residual<0?unsigned(-2*residual-1):unsigned(2*residual);
                    u=books[0].process(coder,u,roughness,intensity,edge,sizeof(T)*8);
                    int delta=(u&1)?-int(u/2)-1:int(u/2);
                    int value=corrected+delta;
                    if(value<0||value>mx)throw End{};
                    if constexpr(D)a[i]=T(value);
                    else if(value!=a[i])throw End{};
                    if(!spatial){
                        rawLoss+=std::abs(value-ref);fitLoss+=std::abs(value-fitted);
                        if(++history==512){history=256;rawLoss/=2;fitLoss/=2;}
                        stats[0]++;stats[1]+=code!=0;stats[2]+=value==ref;
                        stats[3]+=std::abs(value-ref);stats[4]+=std::abs(delta);
                        stats[5]+=delta==0;stats[6]+=(shift.dz==2);
                    }
                    stats[7]+=std::abs(delta);
                    offset.update(value-prediction);errors[j]=unsigned(std::abs(delta));
                    model.train(f,value-avg);
                }
            }
        }
    }
    return coder.finish();
}
}
extern "C" int displacement(const void* data,int width,int w,int h,int d,u8* map,u8* globals,int local) {
    try{
        if(width==1)findMap(static_cast<const u8*>(data),w,h,d,map,globals,local!=0);
        else if(width==2)findMap(static_cast<const uint16_t*>(data),w,h,d,map,globals,local!=0);
        else return 0;
        return 1;
    }catch(...){return 0;}
}
extern "C" size_t residuals(void* data,int width,int w,int h,int d,int mode,const u8* map,
                           u8* buf,size_t cap,int decode,u64* stats) {
    try{
        if(width==1){
            auto p=static_cast<u8*>(data);
            return decode?run<true>(p,w,h,d,mode,map,buf,cap,stats):run<false>(p,w,h,d,mode,map,buf,cap,stats);
        }
        if(width==2){
            auto p=static_cast<uint16_t*>(data);
            return decode?run<true>(p,w,h,d,mode,map,buf,cap,stats):run<false>(p,w,h,d,mode,map,buf,cap,stats);
        }
    }catch(...){}
    return 0;
}

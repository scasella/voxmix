// Integer inference from a closed Z/Y/X prefix. No transmitted motion data.
#include "delta.cpp"

namespace {
constexpr int BAND=8;
struct Vector {
    int x=0,y=0,lag=1; // signed quarter-pixels and positive plane distance
    bool moved() const {return x || y || lag!=1;}
    int key() const {return (lag-1)*81+(y/4+4)*9+x/4+4;}
};
inline Vector from_key(int k){return {4*(k%9-4),4*((k/9)%9-4),1+k/81};}
inline int clip(int v,int high){return std::clamp(v,0,high);}
inline int sub(i64 a,i64 b,i64 c){
    // Quadratic minimum around the integer winner, rounded to quarter pixels.
    i64 curvature=a+c-2*b;
    if(curvature<=0 || a<b || c<b)return 0;
    i64 d=2*(a-c);
    return int(std::clamp<i64>((d+(d<0?-curvature/2:curvature/2))/curvature,-2,2));
}
template<class T> struct Matcher {
    const T* vox; int w,h,area,nx,ny,method;
    i64 score[162]{};int count=0;
    Vector pooled{};
    std::vector<Vector> prev;
    explicit Matcher(const T* a,int W,int H,int m)
        :vox(a),w(W),h(H),area(W*H),nx((W+15)/16),ny((H+BAND-1)/BAND),
         method(m),prev(nx*ny){}
    static int box(const T* p,int w){return int(p[0])+p[1]+p[w]+p[w+1];}
    void begin(int z,int y) {
        if(y==0){
            std::fill_n(score,162,0);count=0;pooled={};return;
        }
        if(!method || w<12 || h<12)return;
        // Update only from complete rows of the preceding band. Every source
        // patch is from an earlier Z plane, including its four-pixel halo.
        int candidates=z>1?162:81;
        for(int v=std::max(4,y-BAND);v+1<y && v+5<h;v+=4){
            for(int x=4;x+5<w;x+=4){
                auto q=vox+z*area+v*w+x;
                int value=box(q,w);
                for(int k=0;k<candidates;k++){
                    auto p=q-(k/81+1)*area+((k/9)%9-4)*w+(k%9-4);
                    score[k]+=std::abs(value-box(p,w));
                }
                ++count;
            }
        }
        pooled={};
        if(count<24 || score[40]==0)return;
        int best=40;
        for(int k=0;k<candidates;k++)if(score[k]<score[best])best=k;
        // Demand a larger margin while the prefix is short.
        int limit=count<160?9:3;
        if(score[best]*100>=score[40]*(100-limit))best=40;
        pooled=from_key(best);
        if(method>=3){
            int dir=method==5?-1:1;
            if(std::abs(pooled.x)<16)pooled.x+=dir*sub(score[best-1],score[best],score[best+1]);
            if(std::abs(pooled.y)<16)pooled.y+=dir*sub(score[best-9],score[best],score[best+9]);
        }
    }
    Vector choose(int z,int y,int x0){
        if(!method||!z)return {};
        int id=(y/BAND)*nx+x0/16;
        if(method!=2)return pooled;
        // Causal L-shaped collar. Only left samples on the CURRENT row are
        // available, so the rest of the support comes from finished rows.
        struct Tap {int i,val;bool row;};
        Tap taps[64];int n=0;
        for(int v=std::max(4,y-8);v+1<y && v+5<h;v+=2)
            for(int u=std::max(4,x0-2);u+1<std::min(w-4,x0+18);u+=2){
                int i=z*area+v*w+u;
                taps[n++]={i,box(vox+i,w),false};
            }
        if(y>=4&&y+4<h)
            for(int u=std::max(4,x0-12);u+1<std::min(w-4,x0);u+=2){
                int i=z*area+y*w+u;
                taps[n++]={i,2*(int(vox[i])+vox[i+1]),true};
            }
        Vector result=pooled;
        if(n>=12){
            int seen[162];std::fill_n(seen,162,-1);
            int best=pooled.key(),cap=1<<25;
            auto cost=[&](int k){
                if(seen[k]!=-1)return seen[k];
                int delta=-(1+k/81)*area+((k/9)%9-4)*w+(k%9-4);
                int sum=0;
                for(int j=0;j<n;j++){
                    auto q=vox+taps[j].i+delta;
                    int pred=taps[j].row?2*(int(q[0])+q[1]):box(q,w);
                    sum+=std::min(cap,std::abs(taps[j].val-pred));
                }
                return seen[k]=sum;
            };
            cap=std::max(4,3*cost(best)/n);seen[best]=-1;
            int ref=cost(best);
            auto compete=[&](int k){
                if(k>=0 && k<(z>1?162:81) && cost(k)<cost(best))best=k;
            };
            if(ref>0){
                compete(40);compete(121);
                if(x0)compete(prev[id-1].key());
                if(y)compete(prev[id-nx].key());
                if(z>1)compete(prev[id].key());
                auto center=from_key(best);
                for(int j=-2;j<=2;j++)for(int i=-2;i<=2;i++){
                    if(std::abs(center.x/4+i)<=4&&std::abs(center.y/4+j)<=4)
                        compete(center.key()+9*j+i);
                }
                if(cost(best)*100<ref*78)result=from_key(best);
            }
        }
        prev[id]=result;
        return result;
    }
    // Negative control: spatially centered blur with noise energy close
    // to that of the same subpixel interpolation. No lateral shift.
    int blur(int src,int x,int y,Vector v)const{
        const int weights[4]={0,11,16,11};
        int a=weights[std::abs(v.x)%4],b=weights[std::abs(v.y)%4];
        int value=0;
        for(int j=-1;j<=1;++j)for(int i=-1;i<=1;++i){
            int weight=(i?a:96-2*a)*(j?b:96-2*b);
            value+=weight*int(vox[src*area+clip(y+j,h-1)*w+clip(x+i,w-1)]);
        }
        return (value+4608)/9216;
    }
    int sample(int src,int xq,int yq)const{
        xq=clip(xq,4*(w-1));yq=clip(yq,4*(h-1));
        int x=xq/4,y=yq/4,fx=xq&3,fy=yq&3;
        const T* p=vox+src*area+y*w+x;
        if(!(fx|fy))return p[0];
        int x1=fx!=0,y1=fy?w:0;
        int top=(4-fx)*int(p[0])+fx*int(p[x1]);
        int bot=(4-fx)*int(p[y1])+fx*int(p[y1+x1]);
        return ((4-fy)*top+fy*bot+8)/16;
    }
};
template<bool D,class T>
size_t tracePass(T* a,int w,int h,int d,int mode,int8_t* log,u8* stream,size_t capacity,u64* stats){
    if(mode<0||mode>7)throw End{};
    Range<D> coder(stream,capacity);
    std::vector<Codebook> books(1);
    Fit intra(false),inter(true);
    Bias bias[18][9]{};
    constexpr int mx=sizeof(T)==1?255:65535;
    // When the matched sample itself is the better estimator, bypass the
    // correction. The comparison only uses errors already decoded.
    i64 rawLoss=0,fitLoss=0;unsigned history=0;
    int pitch=w*h,nx=(w+SIDE-1)/SIDE,ny=(h+BAND-1)/BAND;
    Matcher<T> matcher(a,w,h,mode);
    std::vector<Vector> active(nx);
    std::vector<unsigned> errors(pitch);
    for(int z=0;z<d;z++){
        bool spatial=z==0;
        Fit& model=spatial?intra:inter;
        for(int y=0;y<h;y++){
            if(z && y%BAND==0)matcher.begin(z,y);
            for(int x0=0;x0<w;x0+=SIDE){
                if(z && y%BAND==0){
                    Vector vec=matcher.choose(z,y,x0);
                    if(mode==4){vec.x=-vec.x;vec.y=-vec.y;}
                    if(mode==6)vec={-vec.y,vec.x,vec.lag};
                    if(vec.lag>z || vec.lag<1 || std::abs(vec.x)>16 || std::abs(vec.y)>16)throw End{};
                    active[x0/SIDE]=vec;
                    if(log){
                        int slot=3*(((z-1)*ny+y/BAND)*nx+x0/SIDE);
                        log[slot]=int8_t(vec.x);log[slot+1]=int8_t(vec.y);log[slot+2]=int8_t(vec.lag);
                    }
                }
                Vector shift=active[x0/SIDE];
                for(int x=x0;x<std::min(w,x0+SIDE);x++){
                    int j=y*w+x,i=z*pitch+j;
                    int l=x?a[i-1]:(y?a[i-w]:0),n=y?a[i-w]:l;
                    int nw=(x&&y)?a[i-w-1]:n,ne=(y&&x+1<w)?a[i-w+1]:n;
                    int ll=x>1?a[i-2]:l,nn=y>1?a[i-2*w]:n;
                    int avg=(l+n+1)/2;
                    int f[F]={l-avg,nw-avg,ne-avg,ll-avg,nn-avg};
                    int ref=avg;
                    if(!spatial){
                        int src=z-shift.lag;
                        int sx=4*x+shift.x,sy=4*y+shift.y;
                        if(mode==7){sx=4*x;sy=4*y;}
                        auto tap=[&](int u,int v){
                            return mode==7?matcher.blur(src,u/4,v/4,shift):matcher.sample(src,u,v);
                        };
                        ref=tap(sx,sy);
                        int rw=tap(sx-4,sy),re=tap(sx+4,sy);
                        int rn=tap(sx,sy-4),rs=tap(sx,sy+4);
                        int rdiag=(sx>=4&&sy>=4)?tap(sx-4,sy-4):ref;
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
                        stats[0]++;stats[1]+=(mode==7?shift.lag==2:shift.moved());stats[2]+=value==ref;
                        stats[3]+=std::abs(value-ref);stats[4]+=std::abs(delta);
                        stats[5]+=delta==0;stats[6]+=(shift.lag==2);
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
extern "C" size_t infer_pass(void* data,int width,int w,int h,int d,int mode,int8_t* log,
                           u8* buf,size_t cap,int decode,u64* stats) {
    try{
        if(width==1){
            auto p=static_cast<u8*>(data);
            return decode?tracePass<true>(p,w,h,d,mode,log,buf,cap,stats):tracePass<false>(p,w,h,d,mode,log,buf,cap,stats);
        }
        if(width==2){
            auto p=static_cast<uint16_t*>(data);
            return decode?tracePass<true>(p,w,h,d,mode,log,buf,cap,stats):tracePass<false>(p,w,h,d,mode,log,buf,cap,stats);
        }
    }catch(...){}
    return 0;
}

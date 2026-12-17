// Derived from the frozen ContextLab aligned loop. Only the entropy model changes.
#include "infer.cpp"
#include "mix.hpp"
namespace {
template<bool D,class T>
size_t mixPass(T* a,int w,int h,int d,int mode,int modelID,int32_t* innovations,u8* stream,size_t capacity,u64* stats){
    if(mode!=0||modelID<1||modelID>8)throw End{};
    Adaptive entropy(w,h,modelID,sizeof(T)*8);
    if(innovations && !D)entropy.prices=stats+13;
    Range<D> coder(stream,capacity);
    Fit intra(false),inter(true);
    Bias bias[18][9]{};
    constexpr int mx=sizeof(T)==1?255:65535;
    // When the matched sample itself is the better estimator, bypass the
    // correction. The comparison only uses errors already decoded.
    i64 rawLoss=0,fitLoss=0;unsigned history=0;
    int pitch=w*h;
    Matcher<T> matcher(a,w,h,0);
    std::vector<unsigned> errors(pitch);
    for(int z=0;z<d;z++){
        bool spatial=z==0;
        Fit& model=spatial?intra:inter;
        for(int y=0;y<h;y++){
            for(int x0=0;x0<w;x0+=SIDE){
                Vector shift{};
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
                        auto tap=[&](int u,int v){return matcher.sample(src,u,v);};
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
                    int intensity=lg(prediction+1);
                    int shape=(l>prediction?2:l<prediction?0:1)*3+(n>prediction?2:n<prediction?0:1);
                    auto& offset=bias[intensity][shape];
                    int fitted=std::clamp(prediction+offset.value(),0,mx);
                    bool direct=!spatial && history>=16 && 10*rawLoss<9*fitLoss;
                    int corrected=direct?ref:fitted;
                    // Full signed innovation, including every low bit.
                    int residual=0;
                    if constexpr(!D)residual=int(a[i])-corrected;
                    unsigned u=residual<0?unsigned(-2*residual-1):unsigned(2*residual);
                    auto context=entropy.features(x,y,z,j,corrected,l,n,nw,ne,ref,el,en,ew,ee,spatial,mx);
                    entropy.begin(context,l,n,ref);
                    u=entropy.code(coder,u,context,sizeof(T)*8,stats);
                    int delta=(u&1)?-int(u/2)-1:int(u/2);
                    int value=corrected+delta;
                    if(value<0||value>mx)throw End{};
                    if(innovations)innovations[i]=delta;
                    entropy.observe(j,delta,value);
                    if constexpr(D)a[i]=T(value);
                    else if(value!=a[i])throw End{};
                    if(!spatial){
                        rawLoss+=std::abs(value-ref);fitLoss+=std::abs(value-fitted);
                        if(++history==512){history=256;rawLoss/=2;fitLoss/=2;}
                        stats[0]++;stats[1]+=(shift.moved());stats[2]+=value==ref;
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

extern "C" size_t mix_pass(void* data,int width,int w,int h,int d,int mode,int model,
                         int32_t* errors,u8* buf,size_t cap,int decode,u64* stats) {
    try {
        if(width==1){
            auto p=static_cast<u8*>(data);
            return decode?mixPass<true>(p,w,h,d,mode,model,errors,buf,cap,stats):
                          mixPass<false>(p,w,h,d,mode,model,errors,buf,cap,stats);
        }
        if(width==2){
            auto p=static_cast<uint16_t*>(data);
            return decode?mixPass<true>(p,w,h,d,mode,model,errors,buf,cap,stats):
                          mixPass<false>(p,w,h,d,mode,model,errors,buf,cap,stats);
        }
    }catch(...){}
    return 0;
}

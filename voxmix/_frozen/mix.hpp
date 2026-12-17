// ContextLab is the reference expert. The inner counts, features, logits,
// and gradient updates mirror its frozen model 4; the extra mixer is separate.
#pragma once
#include "entropy.hpp"
#include "experts.hpp"
namespace {
struct Adaptive:ResidualModel {
    Experts extra;
    Adaptive(int w,int h,int model,int width):ResidualModel(w,h,4),extra(model,width){}
    void begin(const Features& f,int l,int n,int ref){extra.begin(f,nextSmooth,l,n,ref);}
    void observe(int j,int delta,int value){
        ResidualModel::observe(j,delta,value);extra.observe(delta,value);
    }
    template<bool D> int emit(Range<D>& range,int bit,int base,const int* x,int size,
            Mixer& old,const Mass& left,const Mass& right,int branch,int slot,u64* stats) {
        auto& weight=old.weight;auto& steps=old.steps;
        i64 total=0;
        for(int i=0;i<size;++i)total+=i64(x[i])*weight[i];
        int p=logit.inverse(base+int(total/65536));
        int b=extra.emit(range,bit,p,left,right,branch,slot,stats);
        // Q8 base-2 logits and Q16 weights. Bound single-event gradients.
        const int error=(1-b)*16384-p;
        const int rate=steps<1536?2048:steps<16384?4096:steps<131072?8192:16384;
        ++steps;
        for(int i=0;i<size;++i){
            int dx=(error*x[i])/rate;
            weight[i]=std::clamp(weight[i]+dx,-2*65536,2*65536);
        }

        return b;
    }
    template<bool D> int event(Range<D>& range,int bit,const Features& f,unsigned ev,
        int stage,int slot,int hist,const Mass& left,const Mass& right,u64* stats) {
        int branch=stage==0?int(ev!=0):stage+1;
        if constexpr(!D)if(prices)range.meter=prices+branch;
        auto& g=table[ev];
        int gp=g.estimate(8192,1);
        unsigned s=f.scale,t=f.tone,r=f.rough;
        unsigned joint=(s/3)*128+t;
        auto& a=get(1,ev,s);auto& b=get(2,ev,joint);
        int ap=a.estimate(gp,32),base=b.estimate(ap,144);
        int result;
        {
            Cell *expert[7]={
                &get(3,ev,t),&get(4,ev,r*32+f.depth/3),
                &get(5,ev,(s/4)*128+f.contrast),
                &get(6,ev,f.history*9+f.signedEdge),
                &get(7,ev,(s/4)*32+f.shape),
                &get(8,ev,(t/3)*32+f.run*4+(r>8)+(r>14)+(r>20)),
                &get(9,ev,unsigned(f.key))};
            int z=logit(base);
            int x[Mixer::N]={256,std::clamp(logit(gp)-z,-1024,1024)};
            for(int i=0;i<7;i++)
                x[2+i]=std::clamp(logit(expert[i]->estimate(base,i==6?64:40))-z,-1024,1024);
            x[9]=hist;
            if(stage==2 && kind!=6)for(int i=0;i<7;++i)x[10+i]=f.cues[i];

            result=emit(range,bit,z,x,stage==2?17:10,mixes[stage][slot],left,right,branch,slot,stats);
            for(auto c:expert)c->train(result);
        }
        g.train(result);a.train(result);b.train(result);return result;
    }
    template<bool D> unsigned code(Range<D>& coder,unsigned u,const Features& f,int width,u64* stats){
        int maxMag=std::max(f.center,f.limit-f.center);
        int bound=lg(unsigned(maxMag))+1;
        int top=lg(u+1),k=0;
        // lower/upper are cumulative masses at the current boundaries of |e|.
        Mass lower{},upper=extra.all;
        for(;k<bound;k++){
            Mass mid=extra.within(1<<k);
            int b=event(coder,top>k,f,k,0,std::min(k,9),histogram(f,0,0,k),mid-lower,upper-mid,stats);
            ++stats[8];
            if(!b){upper=mid;break;}
            lower=mid;
        }
        if(!k){++stats[12];return 0;}
        if(k>width)throw End{};
        int mag=1<<(k-1);
        for(int j=k-1;j>0;--j){
            int half=1<<(j-1);
            if(mag+half>maxMag){++stats[11];continue;}
            int prefix=mag>>j;
            unsigned ev=32+k*256+j*8+(prefix<8?prefix:0);
            Mass mid=extra.within(mag+half);
            int b=event(coder,((u+1)>>j)&1,f,ev,1,std::min(k-1-j,9),histogram(f,mag,j,-1),
                        mid-lower,upper-mid,stats);
            if(b){lower=mid;mag+=half;}else upper=mid;
            ++stats[9];
        }
        int positive;
        if(mag>f.center){positive=1;++stats[11];}
        else if(mag>f.limit-f.center){positive=0;++stats[11];}
        else {
            Mass negative=extra.cdf(f.center-mag+1)-extra.cdf(f.center-mag);
            positive=event(coder,(u+1)&1,f,5000+k,2,std::min(k,9),histogram(f,mag,0,-1),
                           negative,upper-lower-negative,stats);
            ++stats[10];
        }
        return unsigned(2*mag+positive-1);
    }
};
}

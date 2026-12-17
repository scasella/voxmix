// Specialist distributions over the ORIGINAL sample domain. Prefixes denote
// counts or cumulative probability strictly below a sample boundary.
#pragma once
namespace {
struct Mass {
    i64 noise=0, support=0, low=0;
    Mass operator-(const Mass& a)const{return {noise-a.noise,support-a.support,low-a.low};}
};
// Exact prefix sums. 1-based indexing keeps sample zero representable.
struct Tree {
    std::vector<unsigned> nodes;
    explicit Tree(int length):nodes(length+1){}
    void add(int x) {
        for(unsigned i=x+1;i<nodes.size();i+=i&-i)++nodes[i];
    }
    int below(int x)const{
        unsigned s=0;
        for(int i=x;i;i&=i-1)s+=nodes[i];
        return int(s);
    }
};
struct NoiseBin {
    int n=0; i64 signedSum=0,absolute=0;
    void update(int error){
        absolute+=std::abs(error);signedSum+=error;
        if(++n==4096){n/=2;absolute/=2;signedSum/=2;}
    }
    int width(int prior,int m)const{return int((16*absolute+i64(prior)*m)/(n+m));}
    int shift(int prior,int m)const{return int((16*signedSum+i64(prior)*m)/(n+m));}
};
// Two small corrections to ContextLab's log odds. Both are trained on the
// actual mixed probability, while the original model learns independently.
struct Gate {
    static constexpr int N=5;
    int w[N]{};unsigned visits=0;
    int score(const int* x)const{
        i64 sum=0;for(int i=0;i<N;++i)sum+=i64(w[i])*x[i];
        return int(sum/65536);
    }
    void learn(const int* x,int error,int slower){
        int rate=(visits<4096?4096:visits<32768?8192:visits<262144?16384:32768)<<slower;
        ++visits;
        for(int i=0;i<N;++i)
            w[i]=std::clamp(w[i]+error*x[i]/rate,-2*65536,2*65536);
    }
};
struct Experts {
    const int model,extent;
    const bool noise,sparse,modular;
    Tree support,low;
    NoiseBin byLevel[144]{},conditional[144][28]{};
    Gate pooled[4][10]{},regime[4][8]{};
    int level=0,activity=0,center=0,width=0,shift=0,zone=0;
    int seen=0;
    // Cumulative Q18 log likelihood advantage of the learned correction
    // over the untouched ContextLab distribution. Four bits of prior evidence favor ContextLab.
    i64 advantage[4]{-4LL*UNIT,-4LL*UNIT,-4LL*UNIT,-4LL*UNIT};
    Mass all{};
    Experts(int id,int bits):model(id),extent(1<<bits),noise(id!=1&&id!=3&&id!=7),
        sparse((id>=3&&id<=6)||id==8),modular(id==6&&bits==16),support(extent),low(256){}
    void begin(const Features& f,int smooth,int l,int n,int ref) {
        center=f.center;
        // Eight bins per octave. Fit a local noise scale in original ADC units
        // instead of assuming a known detector gain or pedestal.
        int k=lg(unsigned(center+1));
        level=k*8+(((center+1)*8>>k)&7);
        activity=std::min(27,f.scale/3);
        auto& a=byLevel[level];auto& b=conditional[level][activity];
        int common=a.width(smooth+8,24);
        width=std::max(4,b.width(common,64));
        shift=std::clamp(b.shift(a.shift(0,96),96),-2*width,2*width);
        int gap=std::abs(center-l)+std::abs(center-n)+std::abs(center-ref);
        zone=(f.scale>=28)+2*(f.scale>=42)+4*(gap*16>3*(smooth+8));
        all=cdf(extent)-cdf(0);
    }
    void observe(int delta,int value) {
        if(noise){byLevel[level].update(delta);conditional[level][activity].update(delta);}
        if(sparse)support.add(value);
        if(modular)low.add(value&255);
        ++seen;
    }
    Mass cdf(int x)const{
        x=std::clamp(x,0,extent);
        Mass r;
        if(noise){
            // Logistic CDF at the lower edge of this intensity, Q4 scale.
            int z=int((i64(16*(x-center)-8-shift)*512)/(width+4));
            r.noise=logit.inverse(z);
        }
        // Positive pseudocounts allow every novel intensity, even after long
        // constant backgrounds. The periodic prior integrates complete cycles.
        if(sparse)r.support=1024LL*support.below(x)+x;
        if(modular)r.low=i64(x>>8)*seen+low.below(x&255)+x;
        return r;
    }
    Mass within(int radius)const{
        if(radius==0)return {};
        return cdf(center+radius)-cdf(center-radius+1);
    }
    static int probability(i64 a,i64 b,int base,int strength){
        if(a<0||b<0)throw End{};
        return std::clamp(int((a*16384+i64(base)*strength+(a+b+strength)/2)/(a+b+strength)),1,16383);
    }
    template<bool D> int emit(Range<D>& r,int bit,int base,const Mass& a,const Mass& b,int stage,int slot,u64* stats) {
        if(model==1)return r.weighted(base,16384,bit);
        int n=noise?probability(a.noise,b.noise,base,48):base;
        int s=sparse?probability(a.support,b.support,base,256):base;
        int m=modular?probability(a.low,b.low,base,32):base;
        int baseline=logit(base);
        auto d=[&](int p){return std::clamp(logit(p)-baseline,-1024,1024);};
        int inputs[Gate::N]={256,std::clamp(baseline,-768,768),d(n),d(s),d(m)};
        Gate& shared=pooled[stage][slot];Gate& local=regime[stage][zone];
        int candidate=model==5?(base+n+s+1)/3:
            logit.inverse(baseline+shared.score(inputs)+local.score(inputs));
        // Use the prefix likelihood ratio only. A saturated weight never
        // freezes training or the evidence, so the other model can recover.
        int weight=16384;
        bool hedge=model!=5 && model!=8;
        if(hedge){
            i64 z=advantage[stage]/1024;
            weight=z>=Logit::M?16384:z<=-Logit::M?0:logit.inverse(int(z));
        }
        int p=((16384-weight)*base+weight*candidate+8192)>>14;
        int v=r.weighted(p,16384,bit);
        if(hedge)advantage[stage]+=bits(v?16384-candidate:candidate)-bits(v?16384-base:base);

        if(model!=5){
            int error=(1-v)*16384-candidate;
            shared.learn(inputs,error,0);local.learn(inputs,error,1);
        }
        if constexpr(!D)if(r.meter){
            stats[17]+=bits.loss(16384-base,v);stats[18]+=bits.loss(16384-p,v);
            stats[19]+=bits.loss(16384-n,v);stats[20]+=bits.loss(16384-s,v);
            stats[21]+=bits.loss(16384-m,v);stats[22]+=p!=base;
            stats[23]+=weight;stats[24]+=bits.loss(16384-candidate,v);
        }
        return v;
    }
};
}

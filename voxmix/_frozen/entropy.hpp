// ContextLab. Integer probability models reset for each channel.
#pragma once
namespace {
struct Logit {
    static constexpr int M=14*256;
    int16_t stretch[16385]{};
    uint16_t squash[2*M+1]{};
    Logit() {
        for(int p=1;p<16384;p++)stretch[p]=int16_t((bits(p)-bits(16384-p))/1024);
        stretch[0]=stretch[1];stretch[16384]=stretch[16383];
        int p=1;
        for(int z=-M;z<=M;z++) {
            while(p<16383 && stretch[p]+stretch[p+1]<=2*z)++p;
            squash[M+z]=uint16_t(p);
        }
    }
    int operator()(int p)const{return stretch[p];}
    unsigned inverse(int q)const{return squash[std::clamp(q,-M,M)+M];}
};
const Logit logit;
// Every estimate is shrunk toward a lower-order probability. In this model
// the probability is always for the zero branch of the binary range split.
struct Cell {
    uint16_t left=0,n=0;
    int estimate(int prior,int mass)const {
        return (int(left)*16384+prior*mass+((n+mass)>>1))/(n+mass);
    }
    void train(int bit) {
        left+=1-bit;
        if(++n==6144){left=(left+1)/2;n/=2;}
    }
};
struct Features {
    int scale,tone,rough,depth,contrast,signedEdge,history,shape,run;
    int center,limit,key;
    int cues[7];
};
struct Mixer {
    static constexpr int N=17;
    int weight[N]{};u32 steps=0;
    template<bool D> int emit(Range<D>& range,int bit,int base,const int* x,int size) {
        i64 total=0;
        for(int i=0;i<size;++i)total+=i64(x[i])*weight[i];
        int p=logit.inverse(base+int(total/65536));
        int b=range.weighted(p,16384,bit);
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
};
struct ResidualModel {
    // 0 parity, 1 pooled, 2 local scale, 3 geometry, 4 full, 5 stale geometry, 6 no soft signs, 7 early sign
    int w,kind;
    u64* prices=nullptr;
    unsigned streak=0;
    struct Memory {int err=0,smooth=0;};
    std::vector<Memory> last;
    std::vector<unsigned> counts;
    std::vector<Cell> table;
    Mixer mixes[3][10]{};
    int nextSmooth=0;
    Features delayed[263]{};
    unsigned cursor=0;
    explicit ResidualModel(int W,int H,int variant):w(W),kind(variant),last(W*H),
        counts(65536),table(variant?1<<20:0){}
    // Fractional log bins, four per octave.
    static int qlog(unsigned x) {
        int t=lg(x+1);
        return 4*t+int((((x+1)<<2)>>t)&3);
    }
    static int sign(int x){return (x>0)-(x<0);}
    Features features(int x,int y,int z,int j,int p,int l,int n,int nw,int ne,int ref,
                      unsigned el,unsigned en,unsigned ew,unsigned ee,bool spatial,int mx){
        auto a=x?last[j-1]:Memory{},b=y?last[j-w]:a,c=z?last[j]:Memory{};
        int local=(2*el+2*en+ew+ee+3)/6;
        int grad=std::abs(l-n)+std::abs(ne-nw);
        int gap=spatial?0:std::abs(ref-p);
        // A recursive error surface in Q4 with a one-plane lag.
        int smooth=(3*a.smooth+3*b.smooth+2*c.smooth+4)/8;
        if(!x&&y)smooth=b.smooth;
        if(!y)smooth=x?a.smooth:c.smooth;
        nextSmooth=smooth;
        int scale=qlog((smooth+8*local+8*std::abs(c.err)+1)/2);
        int tone=qlog(unsigned(p)*4+3);
        int rough=qlog(local*4+1);
        int depth=qlog(std::abs(c.err)*2);
        int contrast=qlog(grad+gap);
        int se=sign(l+n-2*p)*3+sign(ref-p)+4;
        int history=(sign(a.err)+1)*9+(sign(b.err)+1)*3+sign(c.err)+1;
        int shape=9*(sign(l-p)+1)+3*(sign(n-p)+1)+sign(ref-p)+1;
        int run=std::min(7,lg(streak+1));
        Features f{scale,tone,rough,depth,contrast,se,history,shape,run,p,mx,p,{}};
        // Soft sign evidence. Saturation bounds the gradient at high-contrast edges.
        int den=4+local+smooth/16;
        auto cue=[&](int d){return std::clamp(d*256/den,-512,512);};
        f.cues[0]=cue(a.err);f.cues[1]=cue(b.err);f.cues[2]=cue(c.err);
        f.cues[3]=cue(l-p);f.cues[4]=cue(n-p);f.cues[5]=cue(ref-p);
        f.cues[6]=cue(l+n-nw-p);
        if(kind==5){
            // Negative control. Use a fixed causal delay for contextual features.
            // Feasible bounds still refer to this prediction.
            auto old=delayed[cursor];delayed[cursor]=f;cursor=(cursor+1)%263;
            old.center=p;old.limit=mx;return old;
        }
        return f;
    }
    void observe(int j,int residual,int value) {
        last[j]={residual,(7*nextSmooth+16*std::abs(residual)+4)/8};
        streak=residual?0:streak+1;
        ++counts[value];
    }
    int count(const Features& f,int diff)const{
        int v=f.center+diff;
        return v<0||v>f.limit?0:int(counts[v]);
    }
    // An independent intensity histogram supplies a learned log-odds feature.
    // The table includes only decoded values, including zero, with no LUT sent.
    int histogram(const Features& f,int mag,int j,int prefix,int direction=0,int span=1)const{
        if(kind!=4 && kind!=6 && kind!=7)return 0;
        int a=0,b=0;
        if(prefix>=0){
            if(prefix>2)return 0;
            int lo=(1<<prefix)>>1,hi=1<<prefix;
            for(int v=lo;v<hi;++v)a+=count(f,v)+(v?count(f,-v):0);
            for(int v=hi;v<2*hi;++v)b+=count(f,v)+count(f,-v);
            a*=2;
        }else if(!j){
            if(span>8)return 0;
            for(int v=mag;v<mag+span;++v){a+=count(f,-v);b+=count(f,v);}
        }else {
            if(j>3)return 0;
            int n=1<<(j-1);
            for(int v=mag;v<mag+n;++v){
                if(direction<=0){a+=count(f,-v);b+=count(f,-v-n);}
                if(direction>=0){a+=count(f,v);b+=count(f,v+n);}
            }
        }
        // Equal multiplicative smoothing of the two branches.
        int p=int((i64(a+1)*16384+(a+b+2)/2)/(a+b+2));
        return std::clamp(logit(p),-1792,1792);
    }
    // Separate context families have disjoint storage. Shared slots within
    // one family are deterministic bounded-memory hash collisions.
    Cell& get(unsigned family,unsigned ev,unsigned id){
        u32 key=(ev*0x9e3779b9u)^(id*0x846ca68bu);
        key=(key^(key>>16))*0x7feb352du; key^=key>>16;
        return table[(family<<16)|(key&65535)];
    }
    template<bool D> int event(Range<D>& range,int bit,const Features& f,unsigned ev,
                               int stage,int slot,int hist) {
        if constexpr(!D)if(prices)range.meter=prices+(stage==0?int(ev!=0):stage+1);
        auto& g=table[ev];
        int gp=g.estimate(8192,1);
        if(kind==1){int b=range.weighted(std::clamp(gp,1,16383),16384,bit);g.train(b);return b;}
        unsigned s=f.scale,t=f.tone,r=f.rough;
        unsigned joint=(s/3)*128+t;
        auto& a=get(1,ev,s);auto& b=get(2,ev,joint);
        int ap=a.estimate(gp,32),base=b.estimate(ap,144);
        int result;
        if(kind==2)result=range.weighted(std::clamp(base,1,16383),16384,bit);
        else {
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
            result=mixes[stage][slot].emit(range,bit,z,x,stage==2?17:10);
            for(auto c:expert)c->train(result);
        }
        g.train(result);a.train(result);b.train(result);return result;
    }
    template<bool D> unsigned code(Range<D>& coder,unsigned u,const Features& f,int width,u64* stats) {
        // Zigzag+1 forms {-m,+m} pairs. Decode the exponent, the high
        // magnitude bits, then the sign. Skip branches outside the data range.
        int maxMag=std::max(f.center,f.limit-f.center);
        int bound=lg(unsigned(maxMag))+1;
        int top=lg(u+1),k=0;
        for(;k<bound;k++){
            int b=event(coder,top>k,f,k,0,std::min(k,9),histogram(f,0,0,k));
            ++stats[8];
            if(!b)break;
        }
        if(!k){++stats[12];return 0;}
        if(k>width)throw End{};
        int mag=1<<(k-1);
        int positive=0;
        auto signEvent=[&](int span){
            if(mag>f.center){positive=1;++stats[11];}
            else if(mag>f.limit-f.center){positive=0;++stats[11];}
            else {
                positive=event(coder,(u+1)&1,f,5000+k,2,std::min(k,9),histogram(f,mag,0,-1,0,span));
                ++stats[10];
            }
        };
        int side=0;
        if(kind==7){
            signEvent(mag);
            side=positive?1:-1;
            maxMag=positive?f.limit-f.center:f.center;
        }
        for(int j=k-1;j>0;--j){
            int half=1<<(j-1);
            if(mag+half>maxMag){++stats[11];continue;}
            int prefix=(mag>>j);
            unsigned ev=32+k*256+j*8+(prefix<8?prefix:0);
            int b=event(coder,((u+1)>>j)&1,f,ev,1,std::min(k-1-j,9),histogram(f,mag,j,-1,side));
            mag+=b*half;++stats[9];
        }
        if(kind!=7)signEvent(1);
        return unsigned(2*mag+positive-1);
    }
};
}

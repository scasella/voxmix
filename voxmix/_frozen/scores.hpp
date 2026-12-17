// Integer logarithms for causal scoring and encoder-only rate estimates.
// Repeated squaring produces floor(log2(x) * 2^18) to working precision.
#pragma once
constexpr int UNIT=1<<18;
inline int logUnit(u32 x) {
    if(!x) throw End{};
    int whole=31-__builtin_clz(x);
    u64 m=u64(x)<<(31-whole);
    int log=whole*UNIT;
    for(int i=UNIT/2;i;i>>=1) {
        m=(m*m)>>31;
        if(m>=(u64(1)<<32)) {m>>=1;log+=i;}
    }
    return log;
}
struct Bits {
    int tab[16385]{};
    Bits() {for(unsigned x=1;x<=16384;++x) tab[x]=logUnit(x);}
    int operator()(unsigned x) const {return x<=16384?tab[x]:logUnit(x);}
    int loss(unsigned p,unsigned b) const {
        p=std::clamp(p,1u,16383u);
        return 14*UNIT-tab[b?p:16384-p];
    }
};
const Bits bits;

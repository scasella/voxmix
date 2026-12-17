#include "mix.cpp"
#include <random>
#include <cstdio>
template<class T> void check(int w,int h,int d,std::mt19937& rng,int caseID){
    int n=w*h*d;
    std::vector<T> data(n),out(n);
    for(int i=0;i<n;++i)data[i]=caseID%3==0?T(rng()):caseID%3==1?T((rng()%4)*21845):T(i&1?0:~T(0));
    std::vector<u8> buf(5*sizeof(T)*n+65536);
    std::vector<int32_t> a(n),b(n);
    int p=0;for(int c=1;c<=8;c++){
        u64 s[25]={},t[25]={};
        auto size=mix_pass(data.data(),sizeof(T),w,h,d,p,c,a.data(),buf.data(),buf.size(),0,s);
        std::fill(out.begin(),out.end(),T(0xa5));
        auto used=mix_pass(out.data(),sizeof(T),w,h,d,p,c,b.data(),buf.data(),size,1,t);
        if(!size||size!=used||data!=out||a!=b||memcmp(s,t,13*sizeof(u64)))throw End{};
    }
}
void prefixCheck(){
    // Compare every cumulative index with a direct scan on small arrays.
    std::mt19937 rng(921);
    Experts m(6,16);
    int hist[65536]{},low[256]{};
    for(int t=0;t<16000;++t){
        int v=rng()&65535;
        m.observe(0,v);++hist[v];++low[v&255];
    }
    i64 a=0,b=0;
    for(int x=0;x<=65536;++x){
        Mass q=m.cdf(x);
        if(q.support!=a||q.low!=b)throw End{};
        if(x<65536){a+=1024*hist[x]+1;b+=low[x&255]+1;}
    }
    puts("PASS 65537 prefix boundaries for both intensity distributions");
}
int main(){
    prefixCheck();
    std::mt19937 rng(2461);
    for(int i=0;i<50;++i){
        int w=i==0?1:1+rng()%55,h=i==1?1:1+rng()%47,d=1+rng()%6;
        check<u8>(w,h,d,rng,i);check<uint16_t>(w,h,d,rng,i);
    }
    puts("PASS 800 ASan/UBSan round trips and innovation/telemetry equality checks");
}

// Adapted from the previous 2-D prototype. Integer operations only.
#pragma once
// A byte-renormalized arithmetic coder. A pending carry is propagated before
// writing a run of 0xff bytes. All probabilities use integer arithmetic.
struct Counts {
    unsigned short zero=1,one=1;
    void update(unsigned bit) {
        if (bit) one+=2; else zero+=2;
        if (one+zero>=8192) {
            one=(one+1)/2; zero=(zero+1)/2;
        }
    }
};
struct End {};
#include "scores.hpp"
template<bool Dec> struct Range {
    // The first pass optionally prices the events of a candidate tile.
    // A copy on the second pass still trains the model on the implied symbols.
    u64* meter=nullptr;
    bool implied=false;
    u32 range=~u32(0),code=0;
    u64 low=0;
    size_t pending=1, pos=0;
    u8 carryByte=0;
    u8* bytes;
    const size_t cap;
    u8 get() {
        if(pos>=cap) throw End{};
        return bytes[pos++];
    }
    void put(u8 v) {
        if(pos>=cap) throw End{};
        bytes[pos++]=v;
    }
    explicit Range(u8* data,size_t n):bytes(data),cap(n) {
        if constexpr (Dec) {
            if (get()!=0) throw End{};
            for(int i=0;i<4;i++) code=(code<<8)|get();
        }
    }
    void shift() {
        const u8 carry=low>>32;
        if (u32(low)<0xff000000u || carry) {
            u8 v=carryByte;
            do {put(u8(v+carry));v=255;} while (--pending);
            carryByte=u8(low>>24);
        }
        ++pending;
        low=u32(low<<8);
    }
    unsigned weighted(unsigned nzero,unsigned total,unsigned b) {
        if(implied) return b;
        if constexpr(!Dec) {
            if(meter) *meter+=bits(total)-bits(b?total-nzero:nzero);
        }
        const u32 bound=(range/total)*nzero;
        if constexpr(Dec) b=(code>=bound);
        if (b) {
            if constexpr(Dec) code-=bound;
            else low+=bound;
            range-=bound;
        } else range=bound;
        while(range<(1u<<24)) {
            range<<=8;
            if constexpr(Dec) code=(code<<8)|get();
            else shift();
        }
        return b;
    }
    unsigned bit(Counts& c,unsigned b) {
        unsigned ret=weighted(c.zero,c.zero+c.one,b);
        c.update(ret);
        return ret;
    }
    size_t finish() {
        if constexpr(Dec) {
            if(pos!=cap || code!=0) throw End{};
        } else for(int i=0;i<5;i++) shift();
        return pos;
    }
};

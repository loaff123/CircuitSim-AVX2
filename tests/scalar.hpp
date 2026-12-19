#pragma once
#include <cstdint>
#include <vector>
#include <cassert>
#include <istream>
#include <string>
#include <algorithm>
#include <array>

#ifndef CIRCUIT_DEFINED
struct Circuit {
    int I, F, G, O, M, T;
    uint64_t seed;
    std::vector<int> d;
    std::vector<uint8_t> type;
    std::vector<int> in0, in1, in2;
    std::vector<int> out;
};
std::vector<uint64_t> simulate(const Circuit&);

#endif

namespace scalar {
const std::array<std::string,8> names{"AND","OR","XOR","NAND","NOR","XNOR","NOT","MUX"};
inline Circuit read(std::istream& in) {
    Circuit c{};
    in>>c.I>>c.F>>c.G>>c.O>>c.M>>c.T>>c.seed;
    c.d.resize(c.F);
    for(auto& s:c.d) in>>s;
    for(int i=0;i<c.G;++i){
        std::string op;
        int a,b=-1,d=-1;
        in>>op>>a;
        if(op!="NOT") in>>b;
        if(op=="MUX") in>>d;
        auto t=std::find(names.begin(),names.end(),op);
        assert(t!=names.end());
        c.type.push_back(t-names.begin());
        c.in0.push_back(a); c.in1.push_back(b); c.in2.push_back(d);
    }
    c.out.resize(c.O);
    for(auto& s:c.out) in>>s;
    assert(in);
    return c;
}
inline uint64_t next(uint64_t& state) {
    uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}
inline uint64_t mix(uint64_t x) {return next(x);}

// Small graphs only. Resolve an input recursively, one Boolean at a time.
inline int value(int s, const Circuit& c, std::vector<int>& v) {
    if (v[s]!=-1) return v[s];
    int k=s-2-c.I-c.F;
    int a=value(c.in0[k],c,v);
    if(c.type[k]==6) return v[s]=!a;
    int b=value(c.in1[k],c,v);
    switch(c.type[k]){
        case 0: return v[s]=a&&b;
        case 1: return v[s]=a||b;
        case 2: return v[s]=a!=b;
        case 3: return v[s]=!(a&&b);
        case 4: return v[s]=!(a||b);
        case 5: return v[s]=a==b;
        case 7: return v[s]=a?value(c.in2[k],c,v):b;
    }
    std::abort();
}
struct Frame {
    uint64_t word, digest;
    std::vector<int> signal, after;
};
inline std::vector<uint64_t> run(const Circuit& c,std::vector<Frame>* trace=nullptr){
    std::vector<uint64_t> h(c.M);
    for(int m=0;m<c.M;++m){
        uint64_t rng=mix(c.seed^m);
        std::vector<int> state(c.F), d(c.F), v(2+c.I+c.F+c.G);
        for(int t=0;t<c.T;++t){
            uint64_t r=next(rng);
            std::fill(v.begin(),v.end(),-1);
            v[0]=0; v[1]=1;
            for(int i=0;i<c.I;++i) v[2+i]=(r>>i)&1;
            std::copy(state.begin(),state.end(),v.begin()+2+c.I);
            for(int k=0;k<c.G;++k) value(2+c.I+c.F+k,c,v);
            for(int j=0;j<c.O;++j)
                if(v[c.out[j]]) h[m]^=mix(uint64_t(t)*c.O+j);
            for(int f=0;f<c.F;++f) d[f]=v[c.d[f]];
            if(trace) trace->push_back({r,h[m],v,d});
            state.swap(d);
        }
    }
    return h;
}
}

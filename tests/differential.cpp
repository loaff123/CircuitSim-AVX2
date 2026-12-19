#include "scalar.hpp"
#include <fstream>
#include <iostream>
#include <numeric>
#include <random>
#include <omp.h>

using std::vector;
static std::mt19937_64 rng(0xd1a617a1ULL);
static int pick(int n){return int(rng()%n);}
static int calls=0, probes=0;
static uint64_t checks=0;
static void gate(Circuit& c,int t,int x,int y=-1,int z=-1){
    ++c.G;
    c.type.push_back(t); c.in0.push_back(x);
    c.in1.push_back(t==6?-1:y); c.in2.push_back(t==7?z:-1);
}
static Circuit randomDAG(int g,int f,int o,int m,int t){
    Circuit c{64,f,0,o,m,t,rng(),{},{},{},{},{},{}};
    int base=c.I+c.F+2;
    vector<int> id(base+g);
    std::iota(id.begin(),id.end(),0);
    std::shuffle(id.begin()+base,id.end(),rng);
    for(int k=0;k<g;++k) gate(c,k%8,0,0,0);
    for(int i=0;i<g;++i){
        int k=id[base+i]-base, kind=c.type[k];
        auto input=[&](){return pick(8)?id[pick(base+i)]:pick(2);};
        c.in0[k]=input();
        if(kind!=6) c.in1[k]=pick(6)?input():c.in0[k];
        if(kind==7) c.in2[k]=input();
    }
    for(int i=0;i<f;++i) c.d.push_back(pick(base+g));
    for(int i=0;i<o;++i) c.out.push_back(pick(base+g));
    if(f>=2){c.d[0]=67; c.d[1]=66;}
    if(o>=4){c.out[0]=0;c.out[1]=1;c.out[2]=65;c.out[3]=66;}
    return c;
}
static void save(const Circuit& c){
    std::ofstream f("failed.txt");
    f<<c.I<<' '<<c.F<<' '<<c.G<<' '<<c.O<<' '<<c.M<<' '<<c.T<<' '<<c.seed<<'\n';
    for(int s:c.d) f<<s<<' ';
    f<<'\n';
    for(int k=0;k<c.G;++k){
        f<<scalar::names[c.type[k]]<<' '<<c.in0[k];
        if(c.in1[k]>=0) f<<' '<<c.in1[k];
        if(c.in2[k]>=0) f<<' '<<c.in2[k];
        f<<'\n';
    }
    for(int s:c.out) f<<s<<' ';
    f<<'\n';
}
static bool bad(const Circuit& c){return simulate(c)!=scalar::run(c);}
[[noreturn]] static void fail(Circuit c){
    // Shortest failing prefix, then shrink outputs and remove gates if reproducible.
    for(int t=1;t<c.T;++t){
        Circuit r=c;r.T=t;
        if(bad(r)){c=r;break;}
    }
    for(int j=c.O-1;j>=0 && c.O>1;--j){
        Circuit r=c;r.out.erase(r.out.begin()+j);--r.O;if(bad(r))c=r;
    }
    for(int i=c.G-1;i>=0;--i){
        Circuit r=c;--r.G;r.type.erase(r.type.begin()+i);
        for(auto a:{&r.in0,&r.in1,&r.in2})a->erase(a->begin()+i);
        int v=2+r.I+r.F+i;
        for(auto a:{&r.d,&r.out,&r.in0,&r.in1,&r.in2})
            for(auto& s:*a) s=s==v?0:s-(s>v);
        if(bad(r))c=r;
    }
    save(c);
    std::cerr<<"Mismatch, reduced input in failed.txt, prefix ends at t="<<c.T-1<<"\n";
    for(int s:c.out){
        Circuit r=c;r.O=1;r.out={s};
        if(bad(r)){std::cerr<<"signal "<<s<<"\n";break;}
    }
    std::exit(1);
}
static void compare(const Circuit& c,bool watch=false){
    vector<scalar::Frame> frames;
    auto expected=scalar::run(c,watch?&frames:nullptr);
    for(int n:{1,3,12}){
        omp_set_num_threads(n);
        if(simulate(c)!=expected)fail(c);
        ++calls;
    }
    if(!watch)return;
    // Black-box readout: a single output over two successive prefixes differs
    // by exactly zero or mix(t). This recovers the bit without a hash collision.
    omp_set_num_threads(1);
    Circuit p=c;p.O=1;
    for(int s=0;s<2+c.I+c.F+c.G;++s){
        p.out={s};
        vector<uint64_t> prev(c.M);
        for(int t=0;t<c.T;++t){
            p.T=t+1;
            auto h=simulate(p);++probes;
            if(h.size()!=prev.size())fail(p);
            const auto mask=scalar::mix(t);assert(mask!=0);
            for(int m=0;m<c.M;++m){
                bool v=frames[m*c.T+t].signal[s];
                ++checks;
                if((h[m]^prev[m])!=(v?mask:0)){
                    std::cerr<<"signal "<<s<<" m="<<m<<" t="<<t<<" expected="<<v<<"\n";
                    fail(p);
                }
            }
            prev.swap(h);
        }
    }
}
int main(){
    omp_set_dynamic(0);
    std::ifstream f("tests/feedback.txt"); if(!f)return 2;
    auto demo=scalar::read(f);
    compare(demo,true);
    Circuit swap{64,3,0,5,9,10,~uint64_t(0),{68,66,1},{},{},{},{},{66,67,68,0,1}};
    compare(swap,true);
    // A literal FF pair that swaps, direct outputs, no gates and unsigned wraparound.
    compare(randomDAG(0,2,64,63,7),true);
    compare(randomDAG(0,1,1,1,1),true);
    Circuit adder{64,1,0,4,33,8,123,{68},{},{},{},{},{68,71,72,66}};
    gate(adder,2,2,66);gate(adder,2,67,3);gate(adder,0,2,66);
    gate(adder,0,67,3);gate(adder,1,69,70);gate(adder,7,4,68,71);
    compare(adder,true);
    for(int i=0;i<16;++i)compare(randomDAG(9+i,1+pick(5),1+pick(16),3+pick(9),3+pick(6)),true);
    // Observe all internal signals on compiled graphs as well (M*T >= 256).
    for(int i=0;i<4;++i)compare(randomDAG(45+i*5,7,16,257,5),true);
    for(int n:{513,1537,4096}) {
        Circuit chain{64,4,0,4,n,7,rng(),{67,66,66,69},{},{},{},{},{66,67,68,69}};
        int prev=68;
        for(int k=0;k<2200;++k){
            gate(chain, k%5==0?7:k%7, k%5==0?2:prev,3+k%63,prev);
            prev=69+chain.G;
        }
        chain.d[2]=prev;chain.d[3]=prev-500;
        chain.out[0]=prev;
        compare(chain);
    }
    for(int m:{1,2,31,32,63,64,65,127,128,129,255,256,257,511,512,513,767,768,769,1023,1024,1025,1537,2049,4095,4096,4097})
        compare(randomDAG(43,6,64,m,7));
    for(int i=0;i<160;++i){
        int g=pick(513),ff=1+pick(32),o=1+pick(64),m=1+pick(100),t=1+pick(20);
        compare(randomDAG(g,ff,o,m,t));
    }
    compare(randomDAG(512,32,64,512,64));
    compare(demo);
    std::cout<<"PASS circuits="<<calls/3<<" final_calls="<<calls<<" threads=1,3,12"
             <<" prefix_calls="<<probes<<" signal_bits="<<checks<<" failures=0\n";
}

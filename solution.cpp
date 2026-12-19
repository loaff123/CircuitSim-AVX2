#include <algorithm>
#include <bit>
#include <cstdint>
#include <vector>
#include <cstring>
#include <omp.h>

#if defined(_WIN32) && defined(__x86_64__) && defined(__AVX2__) && defined(__GNUC__) && !defined(SIM_PORTABLE)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define SIM_NATIVE
#endif

struct Circuit {
    int I, F, G, O, M, T;
    uint64_t seed;
    std::vector<int> d;
    std::vector<uint8_t> type;
    std::vector<int> in0, in1, in2;
    std::vector<int> out;
};

namespace {
using Word=uint64_t;
using std::vector;
constexpr Word delta=0x9E3779B97F4A7C15ULL;
inline Word mix(Word x) {
    x+=delta;
    x=(x^(x>>30))*0xBF58476D1CE4E5B9ULL;
    x=(x^(x>>27))*0x94D049BB133111EBULL;
    return x^(x>>31);
}

// A row is a stimulus before the transpose, a bit position afterwards.
// Both directions use little-endian bit numbering.
template<int S=32> inline void transpose(Word* p) {
    constexpr Word mask=~Word(0)/((Word(1)<<S)+1);
    for(int i=0;i<64;i+=S*2)
        for(int j=i;j<i+S;++j){
            Word u=((p[j]>>S)^p[j+S])&mask;
            p[j]^=u<<S;
            p[j+S]^=u;
        }
    if constexpr(S>1) transpose<S/2>(p);
}

// Assign fresh dense IDs in postorder, walking dependencies without recursion.
struct Op {int x,y,z,kind;};
struct Net {
    int base;
    vector<Op> ops;
    vector<int> uses,d,out;
    explicit Net(const Circuit& c):base(2+c.I+c.F),uses(base+c.G){
        vector<int> id(base+c.G,-1), stack;
        for(int i=0;i<base;++i)id[i]=i;
        ops.reserve(c.G);
        auto visit=[&](int root) {
            stack.push_back(root);
            while(!stack.empty()){
                int v=stack.back();
                if(id[v]>=0){stack.pop_back();continue;}
                int k=v-base, a=c.in0[k], b=c.in1[k], e=c.in2[k];
                if(id[a]<0){stack.push_back(a);continue;}
                if(b>=0 && id[b]<0){stack.push_back(b);continue;}
                if(e>=0 && id[e]<0){stack.push_back(e);continue;}
                int x=id[a],y=b<0?0:id[b],z=e<0?0:id[e];
                ++uses[x];
                if(b>=0)++uses[y];
                if(e>=0)++uses[z];
                id[v]=base+int(ops.size());
                ops.push_back({x,y,z,c.type[k]});
                stack.pop_back();
            }
            ++uses[id[root]];
            return id[root];
        };
        for(int v:c.d)d.push_back(visit(v));
        for(int v:c.out)out.push_back(visit(v));
    }
};

// Rewrite Boolean identities, then retain the exact transitive fan-in of
// all outputs and D pins. Aliases map backwards, so no new cycles arise.
[[maybe_unused]] void simplify(Net& n) {
    const int base=n.base;
    vector<int> alias(n.uses.size());
    for(int v=0;v<base;++v)alias[v]=v;
    int v=base;
    for(auto& op:n.ops){
        auto& [x,y,z,t]=op;
        x=alias[x];y=alias[y];z=alias[z];
        int r=v;
        if(t==6){
            if(x<2)r=1-x;
            else if(x>=base && n.ops[x-base].kind==6)r=n.ops[x-base].x;
        }else if(t==7){
            if(x<2)r=x?z:y;
            else if(y==z)r=y;
            else if(y==0 && z==1)r=x;
            else if(y==1 && z==0){t=6;y=z=0;}
        }else if(x<2 || y<2 || x==y){
            if(y<x)std::swap(x,y);
            bool neg=t>=3;
            if(t%3==0)r=x==0?0:y;
            if(t%3==1)r=x==1?1:y;
            if(t%3==2){r=x==y?0:y;neg^=(x==1 && x!=y);}
            if(neg){
                if(r<2)r^=1;
                else {x=r;y=z=0;t=6;r=v;}
            }
        }
        alias[v++]=r;
    }
    std::fill(n.uses.begin(),n.uses.end(),0);
    for(auto pins:{&n.d,&n.out})for(int& s:*pins){
        s=alias[s];
        ++n.uses[s];
    }
    for(int j=int(n.ops.size())-1;j>=0;--j)if(n.uses[base+j]){
        auto [a,b,c,t]=n.ops[j];
        ++n.uses[a];if(t!=6)++n.uses[b];if(t==7)++n.uses[c];
    }
    int dst=base;
    for(int i=base;i<v;++i)if(n.uses[i]){
        auto [a,b,c,t]=n.ops[i-base];
        n.ops[dst-base]={alias[a],alias[b],alias[c],t};
        n.uses[dst]=n.uses[i];alias[i]=dst++;
    }
    n.ops.resize(dst-base);n.uses.resize(dst);
    for(auto pins:{&n.d,&n.out})for(int& s:*pins)s=alias[s];
}

struct alignas(32) Pack {Word data[4];};

struct Portable {
    const Net& n;
    int slots;
    explicit Portable(const Net& net):n(net),slots(net.base+int(net.ops.size())){}
    void eval(Pack* v,int count) const {
        for(int i=0;i<count;++i,v+=slots){
            int dest=n.base;
            for(auto [x,y,z,t]:n.ops){
                for(int j=0;j<4;++j){
                    Word a=v[x].data[j],b=v[y].data[j],r;
                    switch(t){
                        case 0:r=a&b;break;
                        case 1:r=a|b;break;
                        case 2:r=a^b;break;
                        case 3:r=~(a&b);break;
                        case 4:r=~(a|b);break;
                        case 5:r=~(a^b);break;
                        case 6:r=~a;break;
                        default:r=b^((b^v[z].data[j])&a);break;
                    }
                    v[dest].data[j]=r;
                }
                ++dest;
            }
        }
    }
    int loc(int v) const {return v;}
    Word flip(int) const {return 0;}
};

#ifdef SIM_NATIVE
// Tiny x86-64 straight-line compiler. Only fixed AVX2 operations, addresses
// assigned by the allocator, and a counted loop over independent packs.
// The SysV calling convention makes all vector registers volatile.
using Entry=void (__attribute__((sysv_abi)) *)(Pack*,Pack*,Pack*,size_t);
struct Program {
    int slots=0;
    vector<int> home;
    vector<uint8_t> neg;
    void* mem=nullptr;
    ~Program(){ if(mem) VirtualFree(mem,0,MEM_RELEASE); }
    Program()=default;
    Program(const Program&)=delete;
    Program& operator=(const Program&)=delete;
    int loc(int v) const {return home[v];}
    Word flip(int v) const {return Word(0)-neg[v];}
    void eval(Pack* p,int packs) const {
        reinterpret_cast<Entry>(mem)(p,p+slots*packs,p,size_t(slots)*32);
    }
};

struct Compiler {
    Program& p;
    Net& n;
    vector<uint8_t> code;
    vector<int> reg,free_slots,last,cold;
    // YMM15 holds ones, YMM14 is a temporary. owner[r] is the logical signal kept in YMM r.
    int owner[14],age[14],now=0;
    int begin=0;
    enum {And=0xdb,Or=0xeb,Xor=0xef,AndNot=0xdf,Load=0x6f,Store=0x7f};

    void byte(int x){code.push_back(uint8_t(x));}
    void imm(int v){for(int i=0;i<4;i++)byte(unsigned(v)>>(8*i));}
    // Negative operand ~slot denotes [rdi + 32*slot].
    void emit(int op,int dst,int lhs,int rhs){
        if(rhs<8){
            byte(0xc5);byte(((dst<8)<<7)|((15-lhs)<<3)|5);
        }else{
            byte(0xc4);byte(((dst<8)<<7)|0x41);byte(((15-lhs)<<3)|5);
        }
        byte(op);
        if(rhs>=0)byte(0xc0|((dst&7)<<3)|(rhs&7));
        else {byte(0x87|((dst&7)<<3));imm((~rhs)*32);}
    }
    void spill(int r) {
        int v=owner[r];
        if(v<0)return;
        if(n.uses[v] && p.home[v]<0){
            int h;
            auto& pool=last[v]-v>512?cold:free_slots;
            if(pool.empty())h=p.slots++;
            else {h=pool.back();pool.pop_back();}
            p.home[v]=h;
            emit(Store,r,0,~h);
        }
        reg[v]=-1;owner[r]=-1;
    }
    int alloc(){
        int oldest=0;
        for(int i=0;i<14;++i){
            if(owner[i]<0)return i;
            if(age[i]<age[oldest])oldest=i;
        }
        spill(oldest);
        return oldest;
    }
    int src(int v) {
        if(reg[v]<0)return ~p.home[v];
        age[reg[v]]=now;
        return reg[v];
    }
    void drop(int v){
        if(--n.uses[v])return;
        if(reg[v]>=0)owner[reg[v]]=-1;
        if(v>=n.base && p.home[v]>=0)(last[v]-v>512?cold:free_slots).push_back(p.home[v]);
    }
    // Restart each block on the next pack with no live register assumptions.
    void close_block(){
        for(int i=0;i<14;++i)spill(i);
        byte(0x48);byte(0x01);byte(0xcf); // add rdi,rcx (pack stride)
        byte(0x48);byte(0x39);byte(0xf7); // cmp rdi,rsi
        byte(0x0f);byte(0x82);imm(begin-int(code.size())-4); // jb begin
        byte(0x48);byte(0x89);byte(0xd7); // mov rdi,rdx
        begin=int(code.size());
    }
    Compiler(Program& prog,Net& net):p(prog),n(net),reg(n.uses.size(),-1){
        last.resize(n.uses.size());
        int idx=n.base;
        for(auto [a,b,c,t]:n.ops){last[a]=last[b]=last[c]=idx++;}
        for(auto pins:{&n.d,&n.out})for(int s:*pins)last[s]=idx+512;
        p.slots=n.base;
        p.home.assign(n.uses.size(),-1);
        p.neg.resize(n.uses.size());
        for(int i=0;i<n.base;++i)p.home[i]=i;
        std::fill_n(owner,14,-1);
        code.reserve(24*n.ops.size()+64);
        byte(0xf3);byte(0x0f);byte(0x1e);byte(0xfa); // endbr64
        emit(0x76,15,15,15); // vpcmpeqd
        begin=int(code.size());
        int v=n.base;
        for(auto [x,y,z,t]:n.ops){
            ++now;
            int r=alloc();
            // Physical bits equal logical bits XOR neg[v]. Carry this
            // polarity into the next gate instead of materializing a NOT.
            bool a=p.neg[x],b=p.neg[y],inv=false;
            if(t==6){
                emit(Load,r,0,src(x));
                inv=!a;
            }else if(t==7){
                if(a)std::swap(y,z);
                inv=p.neg[y];
                int sel=src(x);
                if(sel<0 && n.uses[x]>1){
                    // Reuse selectors on adjacent branches of a MUX tree.
                    emit(Load,r,0,sel);
                    sel=reg[x]=r;owner[r]=x;age[r]=now;
                    r=alloc();
                    sel=src(x);
                }
                int l=src(y),h=src(z);
                if(sel>=0 && p.neg[y]==p.neg[z]){
                    emit(AndNot,r,sel,l);
                    emit(And,14,sel,h);
                    emit(Or,r,r,14);
                }else{
                    if(l<0 && h>=0)std::swap(l,h);
                    if(l<0){emit(Load,r,0,l);l=r;}
                    emit(Xor,r,l,h);
                    if(p.neg[y]!=p.neg[z])emit(Xor,r,r,15);
                    emit(And,r,r,sel);
                    emit(Xor,r,r,src(y));
                }
            }else {
                int op=Xor;
                if(t%3==2) inv=(t==5)^a^b;
                else {
                    bool isOr=t%3==1;
                    a^=isOr;b^=isOr;
                    inv=(t>=3)^isOr;
                    if(a && b){op=Or;inv=!inv;}
                    else if(a || b){op=AndNot;if(b)std::swap(x,y);}
                    else op=And;
                }
                int l=src(x),h=src(y);
                if(op!=AndNot && l<0 && h>=0)std::swap(l,h);
                if(l<0){emit(Load,r,0,l);l=r;}
                emit(op,r,l,h);
            }
            drop(x);if(t!=6)drop(y);if(t==7)drop(z);
            p.neg[v]=inv;reg[v]=r;owner[r]=v++;age[r]=now;
#ifdef SIM_SPILL_ALL
            // Experimental control: force a memory boundary after every gate.
            for(int i=0;i<14;++i)spill(i);
#endif
            if(int(code.size())-begin>=12288)close_block();
        }
        close_block();
        byte(0xc5);byte(0xf8);byte(0x77);byte(0xc3); // vzeroupper; ret
        void* m=VirtualAlloc(nullptr,code.size(),MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
        if(!m)return;
        std::memcpy(m,code.data(),code.size());
        DWORD old;
        if(VirtualProtect(m,code.size(),PAGE_EXECUTE_READ,&old) &&
           FlushInstructionCache(GetCurrentProcess(),m,code.size()))p.mem=m;
        else VirtualFree(m,0,MEM_RELEASE);
    }
};
#endif

template<class Engine>
vector<Word> run(const Circuit& c,const Net& net,const Engine& engine,int width){
    vector<Word> result(c.M);
    struct Copy {int from,to;Word mask;};
    vector<Copy> direct,fromFF;
    int ff=c.I+2;
    for(int i=0;i<c.F;++i){
        int q=net.d[i];
        auto& list=q>=ff && q<net.base ? fromFF:direct;
        list.push_back({engine.loc(q),ff+i,engine.flip(q)});
    }
    int jobs=(c.M+width*256-1)/(width*256);
    int threads=std::min(jobs,omp_get_max_threads());
    #pragma omp parallel for schedule(static) num_threads(threads) if(threads>1)
    for(int job=0;job<jobs;++job){
        int start=job*width*256;
        int count=std::min(width*256,c.M-start);
        int packs=(count+255)/256;
        vector<Pack> workspace(size_t(engine.slots)*packs);
        vector<Pack> saved(fromFF.size());
        vector<Word> seed(256*packs),hash(256*packs);
        for(int m=0;m<count;++m)seed[m]=mix(c.seed^Word(start+m));
        for(int i=0;i<packs;++i)
            std::fill_n(workspace[i*engine.slots+1].data,4,~Word(0));
        for(int t=0;t<c.T;++t){
            for(int i=0;i<packs;++i){
                auto* v=workspace.data()+i*engine.slots;
                for(int k=0;k<4;++k){
                    alignas(32) Word block[64];
                    for(int m=0;m<64;++m)block[m]=mix(seed[256*i+64*k+m]+delta*t);
                    transpose(block);
                    for(int j=0;j<c.I;++j)v[2+j].data[k]=block[j];
                }
            }
            engine.eval(workspace.data(),packs);
            // XOR an output mask into the selected bit planes of H.
            for(int j=0;j<c.O;++j){
                int q=net.out[j];
                Word bits=mix(Word(t)*c.O+j);
                while(bits){
                    int bit=std::countr_zero(bits);
                    bits&=bits-1;
                    for(int i=0;i<packs;++i){
                        auto& a=workspace[i*engine.slots+engine.loc(q)];
                        for(int k=0;k<4;++k)hash[256*i+64*k+bit]^=a.data[k]^engine.flip(q);
                    }
                }
            }
            for(int i=0;i<packs;++i){
                auto* v=workspace.data()+i*engine.slots;
                // Only direct FF-to-FF arcs can read a slot that is overwritten.
                for(size_t j=0;j<fromFF.size();++j)saved[j]=v[fromFF[j].from];
                for(auto [a,b,mask]:direct)
                    for(int k=0;k<4;++k)v[b].data[k]=v[a].data[k]^mask;
                for(size_t j=0;j<fromFF.size();++j)v[fromFF[j].to]=saved[j];
            }
        }
        for(int i=0;i<256*packs;i+=64)transpose(hash.data()+i);
        std::copy_n(hash.data(),count,result.data()+start);
    }
    return result;
}
}

std::vector<uint64_t> simulate(const Circuit& c) {
    if(!c.M)return {};
    Net net(c);
#ifdef SIM_NATIVE
    if(c.G>=32 && uint64_t(c.M)*c.T>=256){
        simplify(net);
        Program prog;
        { Compiler build(prog,net); }
        if(prog.mem)return run(c,net,prog,2);
    }
#endif
    return run(c,net,Portable(net),1);
}

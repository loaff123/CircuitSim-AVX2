#include "../solution.cpp"
#define CIRCUIT_DEFINED
#include "scalar.hpp"
#include <fstream>
#include <iostream>

// Optional diagnostic. Share the optimizer's actual netlist and code emitter.
// Build this file on its own, unlike the black-box differential test.
int main(int argc, char** argv){
#ifdef SIM_NATIVE
    std::cout<<"id,gates,reachable,simplified,mux,code_bytes,slots_per_pack\n";
    for(int i=1;i<argc;++i) {
        std::ifstream file(argv[i]);
        if(!file)return 1;
        auto c=scalar::read(file);
        Net net(c);
        auto before=net.ops.size();
        simplify(net);
        Program p;
        Compiler build(p,net);
        if(!p.mem)return 2;
        std::cout<<i<<','<<c.G<<','<<before<<','<<net.ops.size()<<','
                 <<std::count(c.type.begin(),c.type.end(),7)<<','
                 <<build.code.size()<<','<<p.slots<<'\n';
    }
#else
    std::cerr<<"Requires the native Windows AVX2 backend.\n";
    return 3;
#endif
}

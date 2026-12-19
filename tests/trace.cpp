#include "scalar.hpp"
#include <fstream>
#include <iomanip>
#include <iostream>
int main(){
    std::ifstream in("tests/feedback.txt");
    if(!in) return 1;
    auto c=scalar::read(in);
    std::vector<scalar::Frame> frames;
    scalar::run(c,&frames);
    assert(scalar::mix(215)==0xe65f073cd2135179ULL);
    assert(frames[0].word==0xb18636313c003ca3ULL);
    assert(frames[0].digest==0x8a53213ac796d923ULL);
    assert(frames[0].after==std::vector<int>({1,0}));
    assert(frames[1].after==std::vector<int>({0,1}));
    assert(frames.back().digest==0xc775796315c95b2aULL);
    std::cout<<"t,r,x,s,A,B,p,q,nextA,nextB,H\n";
    int t=0;
    for(auto& f:frames){
        std::cout<<std::dec<<t++<<','<<std::hex<<std::setfill('0')<<std::setw(16)<<f.word;
        for(int s:{2,3,66,67,69,68}) std::cout<<','<<f.signal[s];
        for(int b:f.after) std::cout<<','<<b;
        std::cout<<','<<std::setw(16)<<f.digest<<'\n';
    }
}

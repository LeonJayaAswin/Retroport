#include "disc_stream.hpp"
#include <cassert>
#include <array>
using retroport::DiscStream;
int main(int argc,char** argv) {
    assert(argc==2);
    for (auto [stride,skip]: {std::pair{2048,0},{2336,8},{2352,16},{2352,24}}) {
        constexpr uint64_t n=300000;
        std::ofstream out(argv[1],std::ios::binary);
        out.write("prefix",6);
        for(auto i: {1,2,3,299999}) {
            out.seekp(6+uint64_t(i)*stride);
            std::array<char,2352> sector{};
            for(int j=0;j<2048;j++) sector[skip+j]=(i+j)%127;
            out.write(sector.data(),stride);
        }
        out.close();
        DiscStream d(argv[1],6,n*stride,stride,skip);
        char buf[3000];
        d.read(n-1,2048,2047,buf,1);
        assert(buf[0]==(299999+2047)%127);
        d.read(1,5047,2047,buf,sizeof buf);
        for(int j=0;j<3000;j++) {
            int p=2047+j;
            assert(buf[j]==(1+p/2048+p%2048)%127);
        }
        d.read(n,0,0,nullptr,0);
        for(auto lba: {uint64_t(1),n,UINT64_MAX}) {
            try { d.read(lba,10,9,buf,2); assert(false); }
            catch(const std::out_of_range&) {}
        }
        try { DiscStream bad(argv[1],6,n*stride+1,stride,skip); assert(false); }
        catch(const std::runtime_error&) {}
    }
}

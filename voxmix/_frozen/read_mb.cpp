// Post-freeze interoperability check. Independent outer parser, identical frozen
// integer decoding core. Handles standalone MixLab policies only. The Python
// entry point handles Guarded / Protected streams with older record types.
#include "mix.cpp"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace mbcheck {
static void require(bool yes,const char* msg) {
    if(!yes)throw std::runtime_error(msg);
}
static u32 word(const u8* p) {
    return u32(p[0])|(u32(p[1])<<8)|(u32(p[2])<<16)|(u32(p[3])<<24);
}
static u32 checksum(const u8* p,size_t size) {
    u32 lut[256];
    for(unsigned i=0;i<256;i++){
        unsigned k=i;
        for(int j=0;j<8;j++)k=(k>>1)^((k&1)?0xedb88320u:0u);
        lut[i]=k;
    }
    u32 c=~0u;
    for(size_t i=0;i<size;i++)c=lut[(c^p[i])&255]^(c>>8);
    return ~c;
}
static std::vector<u8> unpack(std::vector<u8>& packet) {
    const uint16_t host=1;
    require(*reinterpret_cast<const u8*>(&host)==1,"Little-endian host required");
    const auto hdr=packet.data();
    require(packet.size()>=25&&!std::memcmp(hdr,"MB01",4),"Standalone MB01 input required");
    int c=hdr[4],b=hdr[5];
    require(c>=1&&c<=8&&(b==1||b==2)&&hdr[6]==0&&hdr[7]==c,"Channel layout");
    require(packet.size()>=24u+c,"Short descriptor list");
    u32 w=word(hdr+8),h=word(hdr+12),d=word(hdr+16);
    require(w&&h&&d&&w<=65535&&h<=65535&&d<=65535,"Invalid shape");
    size_t pixels=size_t(w)*h*d;
    require(pixels*c*b<=128u*1024*1024,"Volume exceeds raw limit");
    size_t pos=24+c;
    std::vector<u8> output(pixels*b*c);
    std::vector<uint16_t> buffer((pixels*b+1)/2);
    u8* planar=reinterpret_cast<u8*>(buffer.data());
    for(int j=0;j<c;j++){
        const int selector=hdr[24+j];
        require(selector>=200&&selector<=207,"This reader requires all-MixLab channels");
        const int model=selector-199;
        require(packet.size()-pos>=4,"Missing lane length");
        size_t size=word(hdr+pos);pos+=4;
        require(size>=37&&size<=packet.size()-pos,"Invalid lane length");
        u8* q=hdr+pos;
        require(!std::memcmp(q,"MX01",4)&&q[4]==5*model&&q[5]==b,"Invalid inner mode");
        for(int k=6;k<12;k++)require(q[k]==0,"Reserved bits");
        require(!std::memcmp(q+12,hdr+8,12)&&word(q+24)==size-32,"Lane geometry or size");
        std::fill(buffer.begin(),buffer.end(),uint16_t(0x3535));
        u64 stats[25]{};
        size_t used=mix_pass(planar,b,w,h,d,0,model,nullptr,q+32,size-32,1,stats);
        require(used==size-32&&checksum(planar,pixels*b)==word(q+28),"Channel decode or checksum");
        for(size_t i=0;i<pixels;i++)for(int k=0;k<b;k++)
            output[(i*c+j)*b+k]=planar[i*b+k];
        pos+=size;
    }
    require(pos==packet.size(),"Trailing bytes");
    require(checksum(output.data(),output.size())==word(hdr+20),"Interleaved CRC mismatch");
    return output;
}
}
int main(int argc,char** argv) {
    try {
        mbcheck::require(argc==2,"Usage: read_mb input.mb > output.vox");
        std::ifstream file(argv[1],std::ios::binary|std::ios::ate);
        auto length=file.tellg();
        mbcheck::require(file && length>0 && length<=(645ll<<20),"File length or read error");
        std::vector<u8> bytes(static_cast<size_t>(length));
        file.seekg(0);file.read(reinterpret_cast<char*>(bytes.data()),length);
        mbcheck::require(bool(file),"Input read failed");
        auto raw=mbcheck::unpack(bytes);
        std::cout.write(reinterpret_cast<const char*>(raw.data()),raw.size());
        mbcheck::require(bool(std::cout),"Output write failed");
    }catch(const std::exception& ex){std::cerr<<ex.what()<<"\n";return 1;}
    return 0;
}

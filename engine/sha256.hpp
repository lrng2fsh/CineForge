#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
namespace cineforge {
namespace detail {
inline std::uint32_t rotr32(std::uint32_t value,unsigned bits){return (value>>bits)|(value<<(32-bits));}
inline std::uint32_t read_be32(const std::uint8_t* p){return (std::uint32_t(p[0])<<24)|(std::uint32_t(p[1])<<16)|(std::uint32_t(p[2])<<8)|std::uint32_t(p[3]);}
}
inline std::array<std::uint8_t,32> sha256_bytes(const std::uint8_t* data,std::size_t size){
 static constexpr std::uint32_t k[64]={
  0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
  0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
  0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
  0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
  0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
  0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
  0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
  0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
 std::uint32_t h[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
 std::vector<std::uint8_t> message(data,data+size);
 message.push_back(0x80);
 while(message.size()%64!=56)message.push_back(0);
 const std::uint64_t bits=static_cast<std::uint64_t>(size)*8;
 for(int shift=56;shift>=0;shift-=8)message.push_back(static_cast<std::uint8_t>((bits>>shift)&0xff));
 for(std::size_t offset=0;offset<message.size();offset+=64){
  std::uint32_t w[64]{};
  for(unsigned i=0;i<16;++i)w[i]=detail::read_be32(message.data()+offset+i*4);
  for(unsigned i=16;i<64;++i){
   std::uint32_t s0=detail::rotr32(w[i-15],7)^detail::rotr32(w[i-15],18)^(w[i-15]>>3);
   std::uint32_t s1=detail::rotr32(w[i-2],17)^detail::rotr32(w[i-2],19)^(w[i-2]>>10);
   w[i]=w[i-16]+s0+w[i-7]+s1;
  }
  std::uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],hh=h[7];
  for(unsigned i=0;i<64;++i){
   std::uint32_t s1=detail::rotr32(e,6)^detail::rotr32(e,11)^detail::rotr32(e,25);
   std::uint32_t ch=(e&f)^((~e)&g);
   std::uint32_t temp1=hh+s1+ch+k[i]+w[i];
   std::uint32_t s0=detail::rotr32(a,2)^detail::rotr32(a,13)^detail::rotr32(a,22);
   std::uint32_t maj=(a&b)^(a&c)^(b&c);
   std::uint32_t temp2=s0+maj;
   hh=g;g=f;f=e;e=d+temp1;d=c;c=b;b=a;a=temp1+temp2;
  }
  h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;h[5]+=f;h[6]+=g;h[7]+=hh;
 }
 std::array<std::uint8_t,32> out{};
 for(unsigned i=0;i<8;++i)for(unsigned j=0;j<4;++j)out[i*4+j]=static_cast<std::uint8_t>((h[i]>>(24-j*8))&0xff);
 return out;
}
inline std::string sha256_hex(std::string_view data){
 auto bytes=sha256_bytes(reinterpret_cast<const std::uint8_t*>(data.data()),data.size());
 static constexpr char hex[]="0123456789abcdef";
 std::string out;
 out.reserve(64);
 for(auto b:bytes){out.push_back(hex[b>>4]);out.push_back(hex[b&15]);}
 return out;
}
inline std::string sha256_hex(const std::vector<std::uint8_t>& data){
 return sha256_hex(data.empty()?std::string_view{}:std::string_view(reinterpret_cast<const char*>(data.data()),data.size()));
}
}

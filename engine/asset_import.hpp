#pragma once
#include "assets.hpp"
#include "sha256.hpp"
#include <charconv>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>
namespace cineforge {
inline constexpr std::size_t kMaxTextureBytes=4u*1024u*1024u;
inline constexpr std::size_t kMaxMeshBytes=1u*1024u*1024u;
inline constexpr unsigned kMaxTextureDimension=1024u;
inline constexpr std::size_t kMaxTexturePixels=1024u*1024u;
inline constexpr std::size_t kMaxObjVertices=4096u;
inline constexpr std::size_t kMaxObjTriangles=8192u;
struct ImportedTexture {
 std::string path,import_id,sha256;
 unsigned width=0,height=0;
 std::vector<std::uint8_t> bytes;
};
struct ImportedMesh {
 std::string path,import_id,sha256,attach;
 std::vector<Vec3> vertices;
 std::vector<std::uint32_t> indices;
 Vec3 offset;
 double scale=1.0;
 Color color;
};
inline bool digest_matches(std::string_view expected,std::string_view actual){
 if(expected.size()!=actual.size())return false;
 for(std::size_t i=0;i<expected.size();++i){
  unsigned char a=static_cast<unsigned char>(expected[i]);
  if(a>='A'&&a<='Z')a=static_cast<unsigned char>(a-'A'+'a');
  if(a!=static_cast<unsigned char>(actual[i]))return false;
 }
 return true;
}
inline std::vector<std::uint8_t> read_authorized_asset(const std::filesystem::path& root,std::string_view relative,std::size_t max_bytes){
 if(root.empty())throw std::invalid_argument("authorized asset root is required");
 if(!is_safe_local_asset_path(relative))throw std::invalid_argument("unsafe local asset reference path");
 std::error_code ec;
 auto root_canon=std::filesystem::weakly_canonical(std::filesystem::absolute(root,ec),ec);
 if(ec||!std::filesystem::is_directory(root_canon,ec))throw std::invalid_argument("authorized asset root is not a directory");
 auto candidate=root_canon/std::filesystem::path(std::string(relative));
 auto file=std::filesystem::weakly_canonical(candidate,ec);
 if(ec)throw std::invalid_argument("cannot resolve asset path: "+std::string(relative));
 auto root_it=root_canon.begin(),root_end=root_canon.end(),file_it=file.begin(),file_end=file.end();
 for(;root_it!=root_end;++root_it,++file_it){
  if(root_it->empty())continue;
  if(file_it==file_end||*file_it!=*root_it)throw std::invalid_argument("asset path escapes authorized root: "+std::string(relative));
 }
 if(!std::filesystem::is_regular_file(file,ec)||ec)throw std::invalid_argument("asset file not found: "+std::string(relative));
 auto size=std::filesystem::file_size(file,ec);
 if(ec||size==0)throw std::invalid_argument("asset file is empty or unreadable: "+std::string(relative));
 if(size>max_bytes)throw std::invalid_argument("asset file exceeds size limit: "+std::string(relative));
 std::ifstream in(file,std::ios::binary);
 if(!in)throw std::invalid_argument("cannot open asset file: "+std::string(relative));
 std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
 in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
 if(!in||static_cast<std::size_t>(in.gcount())!=bytes.size())throw std::invalid_argument("cannot read asset file: "+std::string(relative));
 return bytes;
}
inline std::uint32_t crc32_bytes(const std::uint8_t* data,std::size_t size){
 std::uint32_t crc=0xffffffffu;
 for(std::size_t i=0;i<size;++i){
  crc^=data[i];
  for(int bit=0;bit<8;++bit)crc=(crc&1)?(0xedb88320u^(crc>>1)):(crc>>1);
 }
 return ~crc;
}
struct PngInfo { unsigned width=0,height=0; };
inline PngInfo validate_png(const std::vector<std::uint8_t>& bytes){
 static constexpr std::uint8_t signature[8]={137,80,78,71,13,10,26,10};
 if(bytes.size()<8+25+12||!std::equal(signature,signature+8,bytes.begin()))throw std::invalid_argument("invalid PNG signature");
 std::size_t pos=8;
  bool seen_ihdr=false,seen_idat=false,ended_idat=false,seen_iend=false;
 unsigned chunks=0;
 PngInfo info;
 while(pos<bytes.size()){
  if(++chunks>128)throw std::invalid_argument("PNG has too many chunks");
  if(bytes.size()-pos<12)throw std::invalid_argument("truncated PNG chunk");
  std::uint32_t length=detail::read_be32(bytes.data()+pos);
  if(length>bytes.size()-pos-12)throw std::invalid_argument("truncated PNG chunk data");
  const std::uint8_t* type=bytes.data()+pos+4;
  for(int i=0;i<4;++i)if(!((type[i]>='A'&&type[i]<='Z')||(type[i]>='a'&&type[i]<='z')))throw std::invalid_argument("invalid PNG chunk type");
  const std::uint8_t* data=bytes.data()+pos+8;
  std::uint32_t stored_crc=detail::read_be32(data+length);
  if(crc32_bytes(type,4+length)!=stored_crc)throw std::invalid_argument("PNG chunk CRC mismatch");
   std::string_view name(reinterpret_cast<const char*>(type),4);
   if(!seen_ihdr){
   if(name!="IHDR"||length!=13)throw std::invalid_argument("PNG must start with a 13-byte IHDR chunk");
   info.width=detail::read_be32(data);
   info.height=detail::read_be32(data+4);
   if(info.width==0||info.height==0||info.width>kMaxTextureDimension||info.height>kMaxTextureDimension||
      static_cast<std::size_t>(info.width)*info.height>kMaxTexturePixels)
    throw std::invalid_argument("PNG dimensions exceed 1024x1024 or 1,048,576 pixels");
   if(data[8]!=8)throw std::invalid_argument("only 8-bit PNG textures are supported");
   unsigned char color_type=data[9];
   if(color_type!=0&&color_type!=2&&color_type!=3&&color_type!=4&&color_type!=6)throw std::invalid_argument("unsupported PNG color type");
   if(data[10]!=0||data[11]!=0||(data[12]!=0&&data[12]!=1))throw std::invalid_argument("unsupported PNG compression, filter or interlace method");
   seen_ihdr=true;
   }else if(name=="IHDR"){
    throw std::invalid_argument("duplicate PNG IHDR chunk");
   }
   if(name=="IDAT"){
    if(ended_idat)throw std::invalid_argument("PNG IDAT chunks must be consecutive");
    seen_idat=true;
   }else if(seen_idat&&name!="IEND")ended_idat=true;
   pos+=12+length;
   if(name=="IEND"){
   if(length!=0)throw std::invalid_argument("invalid PNG IEND chunk");
   seen_iend=true;
   break;
  }
 }
  if(!seen_ihdr||!seen_idat||!seen_iend)throw std::invalid_argument("PNG is missing IHDR, IDAT or IEND");
 if(pos!=bytes.size())throw std::invalid_argument("trailing data after PNG IEND");
 return info;
}
inline ImportedTexture verify_texture(const TextureReference& ref,const std::filesystem::path& root){
 validate_texture_reference(ref);
 auto bytes=read_authorized_asset(root,ref.path,kMaxTextureBytes);
 auto digest=sha256_hex(bytes);
 if(!digest_matches(ref.provenance.validation_hash,digest))throw std::invalid_argument("texture SHA-256 mismatch: "+ref.path);
 auto info=validate_png(bytes);
 ImportedTexture out;
 out.path=ref.path;out.import_id=ref.provenance.import_id;out.sha256=digest;
 out.width=info.width;out.height=info.height;out.bytes=std::move(bytes);
 return out;
}
inline double parse_obj_double(std::string_view token,bool& ok){
 double value=0;
 if(token.empty()){ok=false;return 0;}
 auto result=std::from_chars(token.data(),token.data()+token.size(),value);
 ok=result.ec==std::errc()&&result.ptr==token.data()+token.size()&&std::isfinite(value);
 return value;
}
inline std::uint32_t parse_obj_index(std::string_view token,std::size_t vertex_count){
 if(token.empty())throw std::invalid_argument("empty OBJ face index");
 std::uint32_t value=0;
 auto result=std::from_chars(token.data(),token.data()+token.size(),value);
 if(result.ec!=std::errc()||result.ptr!=token.data()+token.size()||value==0)throw std::invalid_argument("OBJ face indices must be positive integers");
 if(value>vertex_count)throw std::invalid_argument("OBJ face index out of range");
 return value-1;
}
inline std::uint32_t parse_obj_face_vertex(std::string_view token,std::size_t vertex_count){
 auto slash=token.find('/');
 auto first=token.substr(0,slash==std::string_view::npos?token.size():slash);
 auto index=parse_obj_index(first,vertex_count);
 if(slash==std::string_view::npos)return index;
 auto rest=token.substr(slash+1);
 auto second=rest.find('/');
 if(second==std::string_view::npos){
  parse_obj_index(rest,std::numeric_limits<std::uint32_t>::max());
  return index;
 }
 auto tex=rest.substr(0,second);
 auto normal=rest.substr(second+1);
 bool empty_pair=tex.empty()&&normal.empty();
 if(empty_pair||(!tex.empty()&&normal.empty()&&second+1==rest.size()))throw std::invalid_argument("malformed OBJ face reference");
 if(!tex.empty())parse_obj_index(tex,std::numeric_limits<std::uint32_t>::max());
 if(!normal.empty())parse_obj_index(normal,std::numeric_limits<std::uint32_t>::max());
 return index;
}
inline ImportedMesh parse_obj_mesh(std::string_view text,const MeshReference& ref,double height){
 if(text.empty())throw std::invalid_argument("OBJ file is empty");
 for(unsigned char c:text)if(c==0||(c<0x20&&c!='\n'&&c!='\r'&&c!='\t'))throw std::invalid_argument("OBJ contains invalid control characters");
 ImportedMesh out;
 out.path=ref.path;out.attach=ref.attach;out.offset=ref.offset;out.scale=ref.scale;out.color=ref.color;
 std::size_t pos=0,line_number=0;
 while(pos<text.size()){
  std::size_t end=text.find('\n',pos);
  std::string_view line=text.substr(pos,end==std::string_view::npos?std::string_view::npos:end-pos);
  pos=(end==std::string_view::npos)?text.size():end+1;
  ++line_number;
  if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);
  auto comment=line.find('#');
  if(comment!=std::string_view::npos)line=line.substr(0,comment);
  std::vector<std::string_view> tokens;
  std::size_t at=0;
  while(at<line.size()){
   while(at<line.size()&&(line[at]==' '||line[at]=='\t'))++at;
   if(at>=line.size())break;
   std::size_t begin=at;
   while(at<line.size()&&line[at]!=' '&&line[at]!='\t')++at;
   tokens.push_back(line.substr(begin,at-begin));
  }
  if(tokens.empty())continue;
  auto directive=tokens[0];
  auto fail=[&](const std::string& message){return std::invalid_argument("OBJ line "+std::to_string(line_number)+": "+message);};
  if(directive=="v"){
   if(tokens.size()!=4&&tokens.size()!=5)throw fail("vertex requires 3 or 4 coordinates");
   if(out.vertices.size()>=kMaxObjVertices)throw std::invalid_argument("OBJ vertex limit exceeded");
   bool ok=false;Vec3 v{};
   v.x=parse_obj_double(tokens[1],ok);if(!ok)throw fail("invalid vertex coordinate");
   v.y=parse_obj_double(tokens[2],ok);if(!ok)throw fail("invalid vertex coordinate");
   v.z=parse_obj_double(tokens[3],ok);if(!ok)throw fail("invalid vertex coordinate");
   if(tokens.size()==5){double w=parse_obj_double(tokens[4],ok);if(!ok||w!=1.0)throw fail("only homogeneous vertex weight 1.0 is supported");}
   if(std::abs(v.x)>1000.0||std::abs(v.y)>1000.0||std::abs(v.z)>1000.0)throw fail("vertex coordinate magnitude limit exceeded");
   out.vertices.push_back(v);
  }else if(directive=="f"){
   if(tokens.size()<4)throw fail("face requires at least 3 vertices");
   if(tokens.size()-1>64)throw fail("face vertex limit exceeded");
   std::vector<std::uint32_t> face;
   face.reserve(tokens.size()-1);
   for(std::size_t i=1;i<tokens.size();++i)face.push_back(parse_obj_face_vertex(tokens[i],out.vertices.size()));
   for(std::size_t i=1;i+1<face.size();++i){
    if(face[0]==face[i]||face[0]==face[i+1]||face[i]==face[i+1])throw fail("degenerate face");
    if(out.indices.size()/3>=kMaxObjTriangles)throw std::invalid_argument("OBJ triangle limit exceeded");
    out.indices.push_back(face[0]);out.indices.push_back(face[i]);out.indices.push_back(face[i+1]);
   }
  }else if(directive=="vt"||directive=="vn"||directive=="o"||directive=="g"||directive=="s"){
   continue;
  }else if(directive=="mtllib"||directive=="usemtl"){
   throw fail("OBJ materials are not supported");
  }else{
   throw fail("unsupported OBJ directive: "+std::string(directive));
  }
 }
 if(out.vertices.empty()||out.indices.empty())throw std::invalid_argument("OBJ mesh has no vertices or faces");
 for(const auto& v:out.vertices){
  double x=ref.offset.x+ref.scale*v.x,y=ref.offset.y+ref.scale*v.y,z=ref.offset.z+ref.scale*v.z;
  if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||std::abs(x)>height*0.75||y<-height*0.1||y>height*1.3||std::abs(z)>height*0.75)
   throw std::invalid_argument("imported mesh geometry out of character bounds");
 }
 return out;
}
inline ImportedMesh verify_mesh(const MeshReference& ref,const std::filesystem::path& root,double height){
 if(!std::isfinite(height)||height<0.5||height>3.0)throw std::invalid_argument("character height must be 0.5-3.0");
 validate_mesh_reference(ref,height);
 auto bytes=read_authorized_asset(root,ref.path,kMaxMeshBytes);
 auto digest=sha256_hex(bytes);
 if(!digest_matches(ref.provenance.validation_hash,digest))throw std::invalid_argument("mesh SHA-256 mismatch: "+ref.path);
 std::string_view text(reinterpret_cast<const char*>(bytes.data()),bytes.size());
 auto mesh=parse_obj_mesh(text,ref,height);
 if(mesh.vertices.empty()||mesh.indices.empty())throw std::invalid_argument("imported mesh is empty");
 for(const auto& v:mesh.vertices){
  double x=ref.offset.x+ref.scale*v.x,y=ref.offset.y+ref.scale*v.y,z=ref.offset.z+ref.scale*v.z;
  if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||std::abs(x)>height*0.75||y<-height*0.1||y>height*1.3||std::abs(z)>height*0.75)
   throw std::invalid_argument("imported mesh geometry out of character bounds");
 }
 mesh.import_id=ref.provenance.import_id;mesh.sha256=digest;
 return mesh;
}
}

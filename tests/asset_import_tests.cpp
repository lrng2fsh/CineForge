#include "asset_import.hpp"
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
using namespace cineforge;
static void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F f,const char* message="invalid asset input accepted"){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error(message);}
static const std::vector<std::uint8_t> kPng={
 0x89,0x50,0x4e,0x47,0x0d,0x0a,0x1a,0x0a,0x00,0x00,0x00,0x0d,0x49,0x48,0x44,0x52,
 0x00,0x00,0x00,0x02,0x00,0x00,0x00,0x02,0x08,0x06,0x00,0x00,0x00,0x72,0xb6,0x0d,0x24,
 0x00,0x00,0x00,0x14,0x49,0x44,0x41,0x54,0x78,0xda,0x63,0xf8,0xcf,0xc0,0xf0,0x1f,0x0c,
 0x81,0x34,0x10,0x30,0xfc,0x07,0x00,0x47,0xca,0x08,0xf8,0x5b,0x9a,0xa4,0xbe,0x00,0x00,
 0x00,0x00,0x49,0x45,0x4e,0x44,0xae,0x42,0x60,0x82};
struct TreeGuard {
 std::filesystem::path path;
 std::filesystem::path outside;
 ~TreeGuard(){std::error_code ec;std::filesystem::remove_all(path,ec);if(!outside.empty())std::filesystem::remove(outside,ec);}
};
static void write_bytes(const std::filesystem::path& path,const std::vector<std::uint8_t>& bytes){
 std::filesystem::create_directories(path.parent_path());
 std::ofstream out(path,std::ios::binary|std::ios::trunc);
 out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
 if(!out)throw std::runtime_error("cannot write test fixture");
}
static void write_text(const std::filesystem::path& path,const std::string& text){
 write_bytes(path,std::vector<std::uint8_t>(text.begin(),text.end()));
}
static void append_be32(std::vector<std::uint8_t>& out,std::uint32_t v){
 out.push_back(static_cast<std::uint8_t>((v>>24)&0xff));out.push_back(static_cast<std::uint8_t>((v>>16)&0xff));
 out.push_back(static_cast<std::uint8_t>((v>>8)&0xff));out.push_back(static_cast<std::uint8_t>(v&0xff));
}
static void append_chunk(std::vector<std::uint8_t>& out,const char type[4],const std::vector<std::uint8_t>& data){
 append_be32(out,static_cast<std::uint32_t>(data.size()));
 std::size_t start=out.size();
 out.insert(out.end(),type,type+4);
 out.insert(out.end(),data.begin(),data.end());
 append_be32(out,crc32_bytes(out.data()+start,4+data.size()));
}
static std::vector<std::uint8_t> make_png(std::uint32_t width,std::uint32_t height,std::uint8_t depth=8,std::uint8_t color=6,bool iend=true){
 std::vector<std::uint8_t> out={0x89,0x50,0x4e,0x47,0x0d,0x0a,0x1a,0x0a};
 std::vector<std::uint8_t> ihdr;
 append_be32(ihdr,width);append_be32(ihdr,height);
 ihdr.push_back(depth);ihdr.push_back(color);ihdr.push_back(0);ihdr.push_back(0);ihdr.push_back(0);
 append_chunk(out,"IHDR",ihdr);
 append_chunk(out,"IDAT",std::vector<std::uint8_t>{0x78,0x9c,0x63,0x00,0x00,0x00,0x02,0x00,0x01});
 if(iend)append_chunk(out,"IEND",{});
 return out;
}
static AssetProvenance provenance(std::string id,std::string hash){
 AssetProvenance p;p.import_id=std::move(id);p.validation_hash=std::move(hash);p.license="CC0-1.0";p.author="CineForge tests";return p;
}
static TextureReference texture_ref(std::string path,std::string hash){return {std::move(path),provenance("tex_test",std::move(hash))};}
static MeshReference mesh_ref(std::string path,std::string hash){
 MeshReference m;m.path=std::move(path);m.provenance=provenance("mesh_test",std::move(hash));
 m.attach="torso";m.offset={0,1.2,0.2};m.scale=0.5;m.color={0.8,0.7,0.3};return m;
}
int main(){try{
 auto unique=std::chrono::steady_clock::now().time_since_epoch().count();
 std::filesystem::path root=std::filesystem::temp_directory_path()/("cineforge-asset-import-tests-"+std::to_string(unique));
 std::error_code create_error;
 if(!std::filesystem::create_directory(root,create_error)||create_error)throw std::runtime_error("cannot create unique asset import test directory");
 TreeGuard guard{root,root.parent_path()/(root.filename().string()+"-outside.png")};
 std::filesystem::create_directories(root/"characters");
 std::filesystem::create_directories(root/"obj");

 // SHA-256 known vectors (empty, one block, boundary, multi-block, million 'a').
 check(sha256_hex("")=="e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855","sha256 empty");
 check(sha256_hex("abc")=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad","sha256 abc");
 check(sha256_hex("The quick brown fox jumps over the lazy dog")=="d7a8fbb307d7809469ca9abcb0082e4f8d5651e46d3cdb762d02d0bf37c9e592","sha256 fox");
 check(sha256_hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")=="248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1","sha256 two blocks");
 check(sha256_hex(std::string(1000000,'a'))=="cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0","sha256 million a");
 check(sha256_hex(kPng)=="77aacf84048b85ca500ac4a5ab1819471ea492c40ddadb12a511b30c29304d65","sha256 png bytes");

 // Verified local texture: hashing, PNG validation, deterministic repeated verification.
 {
  write_bytes(root/"characters"/"tex.png",kPng);
  TextureReference ref=texture_ref("characters/tex.png",sha256_hex(kPng));
  validate_texture_reference(ref);
  auto first=verify_texture(ref,root);
  auto second=verify_texture(ref,root);
  check(first.width==2&&first.height==2,"png dimensions");
  check(first.import_id=="tex_test"&&first.path=="characters/tex.png","texture metadata");
  check(first.sha256==second.sha256&&first.sha256=="77aacf84048b85ca500ac4a5ab1819471ea492c40ddadb12a511b30c29304d65","texture digest");
  check(first.bytes==kPng&&second.bytes==kPng,"texture bytes deterministic");
  TextureReference upper=ref;for(char& c:upper.provenance.validation_hash)if(c>='a'&&c<='f')c=static_cast<char>(c-'a'+'A');
  check(verify_texture(upper,root).sha256==first.sha256,"uppercase digest accepted");
  TextureReference mismatched=ref;mismatched.provenance.validation_hash=std::string(64,'0');
  rejects([&]{verify_texture(mismatched,root);},"texture digest mismatch accepted");
  rejects([&]{verify_texture(texture_ref("characters/missing.png",sha256_hex(kPng)),root);},"missing texture accepted");
  rejects([&]{verify_texture(ref,std::filesystem::path{});},"empty root accepted");
  rejects([&]{verify_texture(ref,root/"missing-root");},"missing root accepted");
  rejects([&]{verify_texture(texture_ref("characters/tex.jpg",sha256_hex(kPng)),root);},"non-png texture accepted");
  for(const char* unsafe:{"../outside.png","/absolute.png","C:/absolute.png","characters\\tex.png","characters//tex.png","./characters/tex.png","characters/../tex.png"}){
   rejects([&]{verify_texture(texture_ref(unsafe,sha256_hex(kPng)),root);},"unsafe texture path accepted");
  }
 }
 // PNG structural and limit validation.
 {
  check(validate_png(make_png(16,16)).width==16,"minimal generated png");
  rejects([&]{validate_png(make_png(2048,16));},"oversized png width accepted");
  rejects([&]{validate_png(make_png(16,1025));},"oversized png height accepted");
  rejects([&]{validate_png(make_png(0,16));},"zero png dimension accepted");
  rejects([&]{validate_png(make_png(16,16,16));},"16-bit png accepted");
  rejects([&]{validate_png(make_png(16,16,8,7));},"invalid png color type accepted");
  rejects([&]{validate_png(make_png(16,16,8,6,false));},"missing png IEND accepted");
  auto bad_crc=kPng;bad_crc[30]^=0xff;
  rejects([&]{validate_png(bad_crc);},"bad png CRC accepted");
  auto bad_sig=kPng;bad_sig[1]=0;
  rejects([&]{validate_png(bad_sig);},"bad png signature accepted");
  auto trailing=kPng;trailing.push_back(0);
  rejects([&]{validate_png(trailing);},"trailing png data accepted");
 }
 // Structural provenance, license and recipe validation.
 {
  CharacterRecipe recipe;
  recipe.texture=texture_ref("characters/tex.png",sha256_hex(kPng));
  validate_character_recipe(recipe);
  auto normalized=normalize_character_recipe(recipe);
  check(normalized.texture&&normalized.texture->provenance.import_id=="tex_test","texture reference normalized");
  auto bad=recipe;bad.texture->provenance.license.clear();rejects([&]{validate_character_recipe(bad);},"empty license accepted");
  bad=recipe;bad.texture->provenance.license="CC0\nmalicious";rejects([&]{validate_character_recipe(bad);},"control license accepted");
  bad=recipe;bad.texture->provenance.author.clear();rejects([&]{validate_character_recipe(bad);},"empty author accepted");
  bad=recipe;bad.texture->provenance.import_id="Tex";rejects([&]{validate_character_recipe(bad);},"malformed import id accepted");
  bad=recipe;bad.texture->provenance.source_type="verified_url";rejects([&]{validate_character_recipe(bad);},"verified_url accepted");
  bad=recipe;bad.texture->provenance.validation_hash="abc";rejects([&]{validate_character_recipe(bad);},"short digest accepted");
  bad=recipe;bad.texture->provenance.requires_anim_support=true;rejects([&]{validate_character_recipe(bad);},"anim support texture accepted");
  bad=recipe;bad.texture->provenance.version=2;rejects([&]{validate_character_recipe(bad);},"unsupported version accepted");
  bad=recipe;bad.texture->path="characters/tex.bmp";rejects([&]{validate_character_recipe(bad);},"non-png extension accepted");
  bad=recipe;bad.texture->path="../tex.png";rejects([&]{validate_character_recipe(bad);},"traversal texture accepted");
  auto legacy=recipe;legacy.texture.reset();legacy.asset_ref="characters/tex.png";legacy.asset_sha256=sha256_hex(kPng);
  rejects([&]{validate_character_recipe(legacy);},"deprecated flat asset ref accepted");
  auto digest_only=recipe;digest_only.texture.reset();digest_only.asset_sha256=sha256_hex(kPng);
  rejects([&]{validate_character_recipe(digest_only);},"digest without asset ref accepted");
  CharacterRecipe both;both.texture=texture_ref("characters/tex.png",sha256_hex(kPng));
  both.mesh=mesh_ref("obj/crest.obj",sha256_hex(kPng));both.mesh->provenance.import_id="tex_test";
  rejects([&]{validate_character_recipe(both);},"duplicate import id accepted");
  CharacterRecipe mesh_recipe;mesh_recipe.mesh=mesh_ref("obj/crest.obj",sha256_hex(kPng));
  validate_character_recipe(mesh_recipe);
  auto bad_mesh=mesh_recipe;bad_mesh.mesh->attach="actor";rejects([&]{validate_character_recipe(bad_mesh);},"unsupported mesh attach accepted");
  bad_mesh=mesh_recipe;bad_mesh.mesh->scale=0.01;rejects([&]{validate_character_recipe(bad_mesh);},"tiny mesh scale accepted");
  bad_mesh=mesh_recipe;bad_mesh.mesh->scale=std::numeric_limits<double>::quiet_NaN();rejects([&]{validate_character_recipe(bad_mesh);},"nan mesh scale accepted");
  bad_mesh=mesh_recipe;bad_mesh.mesh->offset={5,1,0};rejects([&]{validate_character_recipe(bad_mesh);},"out-of-bounds mesh offset accepted");
  bad_mesh=mesh_recipe;bad_mesh.mesh->color={2,0,0};rejects([&]{validate_character_recipe(bad_mesh);},"invalid mesh color accepted");
  bad_mesh=mesh_recipe;bad_mesh.mesh->path="obj/crest.glb";rejects([&]{validate_character_recipe(bad_mesh);},"glb mesh accepted");
  bad_mesh=mesh_recipe;bad_mesh.mesh->provenance.requires_anim_support=true;rejects([&]{validate_character_recipe(bad_mesh);},"rigged mesh accepted");
 }

 // Verified OBJ mesh parsing, triangulation, metadata and determinism.
 {
  std::string obj="# original crest\nv -0.2 -0.2 0\nv 0.2 -0.2 0\nv 0.2 0.2 0\nv -0.2 0.2 0\nvt 0 0\nvn 0 0 1\nf 1/1/1 2/2/1 3/3/1 4/4/1\n";
  write_text(root/"obj"/"crest.obj",obj);
  MeshReference ref=mesh_ref("obj/crest.obj",sha256_hex(obj));
  validate_mesh_reference(ref,1.8);
  auto mesh=verify_mesh(ref,root,1.8);
  check(mesh.vertices.size()==4&&mesh.indices.size()==6,"OBJ quad triangulation");
  check(mesh.indices[0]==0&&mesh.indices[1]==1&&mesh.indices[2]==2&&mesh.indices[3]==0&&mesh.indices[4]==2&&mesh.indices[5]==3,"OBJ fan winding");
  check(mesh.attach=="torso"&&mesh.scale==0.5&&mesh.offset.y==1.2&&mesh.color.g==0.7,"mesh placement metadata");
  check(mesh.import_id=="mesh_test"&&mesh.sha256==sha256_hex(obj),"mesh provenance fields");
  auto mesh2=verify_mesh(ref,root,1.8);
  check(mesh2.vertices.size()==mesh.vertices.size()&&mesh2.indices==mesh.indices&&mesh2.sha256==mesh.sha256,"mesh determinism");
  std::string tri="v 0 0 0\nv 0.1 0 0\nv 0 0.1 0\nf 1//1 2//2 3//3\n";
  write_text(root/"obj"/"tri.obj",tri);
  auto tri_mesh=verify_mesh(mesh_ref("obj/tri.obj",sha256_hex(tri)),root,1.8);
  check(tri_mesh.indices.size()==3,"OBJ v//vn face and triangle");
  MeshReference bad=ref;bad.provenance.validation_hash=std::string(64,'a');
  rejects([&]{verify_mesh(bad,root,1.8);},"mesh digest mismatch accepted");
  rejects([&]{verify_mesh(mesh_ref("obj/missing.obj",sha256_hex(obj)),root,1.8);},"missing mesh accepted");
 }
 // OBJ rejection paths.
 {
  auto rejects_obj=[&](const std::string& name,const std::string& text,double height=1.8){
   write_text(root/"obj"/name,text);
   MeshReference ref=mesh_ref("obj/"+name,sha256_hex(text));
   rejects([&]{verify_mesh(ref,root,height);},"invalid OBJ accepted");
  };
  rejects_obj("mtl.obj","mtllib foo.mtl\nv 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
  rejects_obj("usemtl.obj","usemtl foo\nv 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
  rejects_obj("neg.obj","v 0 0 0\nv 1 0 0\nv 0 1 0\nf -1 2 3\n");
  rejects_obj("zero.obj","v 0 0 0\nv 1 0 0\nv 0 1 0\nf 0 2 3\n");
  rejects_obj("range.obj","v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 4\n");
  rejects_obj("short.obj","v 0 0 0\nv 1 0 0\nf 1 2\n");
  rejects_obj("degenerate.obj","v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 1 2\n");
  rejects_obj("nan.obj","v nan 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
  rejects_obj("weight.obj","v 0 0 0 2\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
  rejects_obj("directive.obj","v 0 0 0\nv 1 0 0\nv 0 1 0\nl 1 2\n");
  rejects_obj("bounds.obj","v 0 0 0\nv 100 0 0\nv 0 1 0\nf 1 2 3\n");
  rejects_obj("empty.obj","# no geometry\n");
  std::string vertices="v 0 0 0\nv 1 0 0\nv 0 1 0\n",many=vertices;
  for(int i=0;i<4097;++i)many+="v 0 0 0\n";
  write_text(root/"obj"/"too_many_vertices.obj",many);
  rejects([&]{verify_mesh(mesh_ref("obj/too_many_vertices.obj",sha256_hex(many)),root,1.8);},"too many OBJ vertices accepted");
  std::string faces=vertices;
  for(int i=0;i<8193;++i)faces+="f 1 2 3\n";
  write_text(root/"obj"/"too_many_faces.obj",faces);
  rejects([&]{verify_mesh(mesh_ref("obj/too_many_faces.obj",sha256_hex(faces)),root,1.8);},"too many OBJ triangles accepted");
 }
 // File size limits and symlink escape (when the platform permits symlink creation).
 {
  std::vector<std::uint8_t> big(kMaxTextureBytes+1,0);
  write_bytes(root/"characters"/"big.png",big);
  rejects([&]{verify_texture(texture_ref("characters/big.png",sha256_hex(big)),root);},"oversized texture file accepted");
  std::vector<std::uint8_t> big_mesh(kMaxMeshBytes+1,' ');
  write_bytes(root/"obj"/"big.obj",big_mesh);
  rejects([&]{verify_mesh(mesh_ref("obj/big.obj",sha256_hex(big_mesh)),root,1.8);},"oversized mesh file accepted");
   write_bytes(guard.outside,kPng);
  std::error_code ec;
    std::filesystem::create_symlink(guard.outside,root/"characters"/"link.png",ec);
  if(!ec){
   rejects([&]{verify_texture(texture_ref("characters/link.png",sha256_hex(kPng)),root);},"symlink escape accepted");
  }
  }
 std::cout<<"asset import tests passed\n";
 return 0;
}catch(const std::exception& e){std::cerr<<"asset import tests failed: "<<e.what()<<"\n";return 1;}
}

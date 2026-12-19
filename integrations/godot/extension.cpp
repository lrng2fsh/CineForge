#include "core.hpp"
#include "world.hpp"
#include "choreography.hpp"
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/godot.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <cmath>
using namespace godot;
class CineForgeBridge : public RefCounted {
 GDCLASS(CineForgeBridge, RefCounted)
protected:
 static void _bind_methods(){
 ClassDB::bind_method(D_METHOD("encounter","separation","gap","seconds","fps"), &CineForgeBridge::encounter);
 ClassDB::bind_method(D_METHOD("generate_world","seed","count","extent"), &CineForgeBridge::generate_world);
 ClassDB::bind_method(D_METHOD("humanoid","height"), &CineForgeBridge::humanoid);
 ClassDB::bind_method(D_METHOD("walk","start","end","seconds","fps"), &CineForgeBridge::walk);
 }
public:
 Array encounter(double separation,double gap,double seconds,int fps){
 Array out; if(fps<=0)return out;
 try { for(auto f:cineforge::encounter(separation,gap,seconds,fps)){
 Dictionary d; d["a"]=Vector3(f.a.x,f.a.y,f.a.z); d["b"]=Vector3(f.b.x,f.b.y,f.b.z); d["camera"]=Vector3(f.camera.x,f.camera.y,f.camera.z); d["target"]=Vector3(f.target.x,f.target.y,f.target.z); d["gait_a"]=f.gait_a; d["gait_b"]=f.gait_b; out.append(d);
 }}catch(const std::invalid_argument&){} return out;
 }
 Array generate_world(int64_t seed,int count,double extent){
 Array out; if(seed<0||seed>4294967295LL||count<0||count>10000||!std::isfinite(extent)||extent<4||extent>10000)return out;
 for(const auto& p:cineforge::generate_world(static_cast<unsigned>(seed),static_cast<unsigned>(count),extent)){
 Dictionary d; d["kind"]=p.kind==cineforge::PropKind::tree?0:1; d["position"]=Vector3(p.position.x,p.position.y,p.position.z); d["scale"]=p.scale; out.append(d);
 } return out;
 }
 Array humanoid(double h){
 Array out; if(!std::isfinite(h)||h<=0||h>100)return out;
 for(auto b:cineforge::humanoid(h)){Dictionary d;d["center"]=Vector3(b.center.x,b.center.y,b.center.z);d["size"]=Vector3(b.size.x,b.size.y,b.size.z);out.append(d);}return out;
 }
 Array walk(Vector3 a,Vector3 b,double s,int fps){
 Array out;if(!std::isfinite(s)||s<=0||fps<=0||s*fps>1000000)return out;
 for(auto f:cineforge::walk({a.x,a.y,a.z},{b.x,b.y,b.z},s,fps)){Dictionary d;d["time"]=f.time;d["position"]=Vector3(f.position.x,f.position.y,f.position.z);d["angle"]=f.limb_angle;out.append(d);}return out;
 }
};
void init(ModuleInitializationLevel l){if(l==MODULE_INITIALIZATION_LEVEL_SCENE)ClassDB::register_class<CineForgeBridge>();}
void uninit(ModuleInitializationLevel){}
extern "C" GDExtensionBool GDE_EXPORT cineforge_init(GDExtensionInterfaceGetProcAddress p,GDExtensionClassLibraryPtr l,GDExtensionInitialization* i){
 GDExtensionBinding::InitObject obj(p,l,i);obj.register_initializer(init);obj.register_terminator(uninit);obj.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);return obj.init();
}

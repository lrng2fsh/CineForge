#pragma once
#include <charconv>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace cineforge {
struct Json {
 enum class Kind { Null, Bool, Number, String, Array, Object };
 Kind kind=Kind::Null;
 bool boolean=false;
 std::string text;
 std::vector<Json> items;
 std::vector<std::pair<std::string,Json>> fields;

 static Json null(){return {};}
 static Json boolean_value(bool value){Json j;j.kind=Kind::Bool;j.boolean=value;return j;}
 static Json number_token(std::string token){Json j;j.kind=Kind::Number;j.text=std::move(token);return j;}
 static Json number(double value){
  if(!std::isfinite(value))throw std::invalid_argument("JSON number must be finite");
  char buffer[64]{};auto result=std::to_chars(buffer,buffer+sizeof(buffer),value,std::chars_format::general,10);
  if(result.ec!=std::errc())throw std::invalid_argument("cannot format JSON number");
  return number_token(std::string(buffer,result.ptr));
 }
 static Json string_value(std::string value){Json j;j.kind=Kind::String;j.text=std::move(value);return j;}
 static Json array(){Json j;j.kind=Kind::Array;return j;}
 static Json object(){Json j;j.kind=Kind::Object;return j;}

 const Json* find(std::string_view key)const{
  for(const auto& [name,value]:fields)if(name==key)return &value;
  return nullptr;
 }
 Json* find(std::string_view key){
  for(auto& [name,value]:fields)if(name==key)return &value;
  return nullptr;
 }
 const Json& at(std::string_view key)const{
  auto* value=find(key);if(!value)throw std::invalid_argument("missing JSON field: "+std::string(key));
  return *value;
 }
 Json& at(std::string_view key){
  auto* value=find(key);if(!value)throw std::invalid_argument("missing JSON field: "+std::string(key));
  return *value;
 }
 bool has(std::string_view key)const{return find(key)!=nullptr;}
 void set(std::string key,Json value){
  for(auto& entry:fields)if(entry.first==key){entry.second=std::move(value);return;}
  fields.emplace_back(std::move(key),std::move(value));
 }
 void erase(std::string_view key){
  for(auto it=fields.begin();it!=fields.end();++it)if(it->first==key){fields.erase(it);return;}
 }
};

namespace detail {
struct JsonParser {
 std::string_view input;
 std::size_t pos=0;
 std::size_t nodes=0;
 static constexpr std::size_t kMaxInput=16u*1024u*1024u;
 static constexpr std::size_t kMaxNodes=500000u;
 static constexpr unsigned kMaxDepth=64u;

 [[noreturn]] void fail(const std::string& message)const{
  throw std::invalid_argument("JSON parse error at byte "+std::to_string(pos)+": "+message);
 }
 void skip_space(){
  while(pos<input.size()){
   char c=input[pos];
   if(c==' '||c=='\t'||c=='\n'||c=='\r')++pos;
   else break;
  }
 }
 char take(){
  if(pos>=input.size())fail("unexpected end of input");
  return input[pos++];
 }
 static unsigned hex_digit(char c){
  if(c>='0'&&c<='9')return static_cast<unsigned>(c-'0');
  if(c>='a'&&c<='f')return static_cast<unsigned>(c-'a'+10);
  if(c>='A'&&c<='F')return static_cast<unsigned>(c-'A'+10);
  return 16u;
 }
 void append_utf8(std::string& out,std::uint32_t cp){
  if(cp<=0x7f)out.push_back(static_cast<char>(cp));
  else if(cp<=0x7ff){
   out.push_back(static_cast<char>(0xc0|(cp>>6)));
   out.push_back(static_cast<char>(0x80|(cp&0x3f)));
  }else if(cp<=0xffff){
   out.push_back(static_cast<char>(0xe0|(cp>>12)));
   out.push_back(static_cast<char>(0x80|((cp>>6)&0x3f)));
   out.push_back(static_cast<char>(0x80|(cp&0x3f)));
  }else{
   out.push_back(static_cast<char>(0xf0|(cp>>18)));
   out.push_back(static_cast<char>(0x80|((cp>>12)&0x3f)));
   out.push_back(static_cast<char>(0x80|((cp>>6)&0x3f)));
   out.push_back(static_cast<char>(0x80|(cp&0x3f)));
  }
 }
 std::uint32_t parse_u16(){
  if(input.size()-pos<4)fail("truncated unicode escape");
  std::uint32_t value=0;
  for(int i=0;i<4;++i){
   unsigned digit=hex_digit(input[pos++]);
   if(digit>15)fail("invalid unicode escape digit");
   value=(value<<4)|digit;
  }
  return value;
 }
 std::string parse_string(){
  if(take()!='"')fail("expected string");
  std::string out;
  while(true){
   if(pos>=input.size())fail("unterminated string");
   unsigned char c=static_cast<unsigned char>(input[pos++]);
   if(c=='"')return out;
   if(c<0x20)fail("unescaped control character in string");
   if(c!='\\'){out.push_back(static_cast<char>(c));continue;}
   if(pos>=input.size())fail("unterminated escape");
   char escape=input[pos++];
   switch(escape){
    case '"':out.push_back('"');break;
    case '\\':out.push_back('\\');break;
    case '/':out.push_back('/');break;
    case 'b':out.push_back('\b');break;
    case 'f':out.push_back('\f');break;
    case 'n':out.push_back('\n');break;
    case 'r':out.push_back('\r');break;
    case 't':out.push_back('\t');break;
    case 'u':{
     std::uint32_t cp=parse_u16();
     if(cp>=0xd800&&cp<=0xdbff){
      if(input.size()-pos<2||input[pos]!='\\'||input[pos+1]!='u')fail("missing low surrogate");
      pos+=2;
      std::uint32_t low=parse_u16();
      if(low<0xdc00||low>0xdfff)fail("invalid low surrogate");
      cp=0x10000+((cp-0xd800)<<10)+(low-0xdc00);
     }else if(cp>=0xdc00&&cp<=0xdfff)fail("unexpected low surrogate");
     append_utf8(out,cp);
     break;
    }
    default:fail("invalid string escape");
   }
  }
 }
 Json parse_number(){
  std::size_t start=pos;
  if(input[pos]=='-')++pos;
  if(pos>=input.size())fail("invalid number");
  if(input[pos]=='0')++pos;
  else if(input[pos]>='1'&&input[pos]<='9'){
   while(pos<input.size()&&input[pos]>='0'&&input[pos]<='9')++pos;
  }else fail("invalid number");
  if(pos<input.size()&&input[pos]=='.'){
   ++pos;
   if(pos>=input.size()||input[pos]<'0'||input[pos]>'9')fail("invalid number fraction");
   while(pos<input.size()&&input[pos]>='0'&&input[pos]<='9')++pos;
  }
  if(pos<input.size()&&(input[pos]=='e'||input[pos]=='E')){
   ++pos;
   if(pos<input.size()&&(input[pos]=='+'||input[pos]=='-'))++pos;
   if(pos>=input.size()||input[pos]<'0'||input[pos]>'9')fail("invalid number exponent");
   while(pos<input.size()&&input[pos]>='0'&&input[pos]<='9')++pos;
  }
  return Json::number_token(std::string(input.substr(start,pos-start)));
 }
 Json parse_value(unsigned depth){
  if(depth>kMaxDepth)fail("nesting limit exceeded");
  if(++nodes>kMaxNodes)fail("node limit exceeded");
  skip_space();
  if(pos>=input.size())fail("unexpected end of input");
  char c=input[pos];
  if(c=='{')return parse_object(depth);
  if(c=='[')return parse_array(depth);
  if(c=='"')return Json::string_value(parse_string());
  if(c=='-'||(c>='0'&&c<='9'))return parse_number();
  if(input.substr(pos,4)=="true"){pos+=4;return Json::boolean_value(true);}
  if(input.substr(pos,5)=="false"){pos+=5;return Json::boolean_value(false);}
  if(input.substr(pos,4)=="null"){pos+=4;return Json::null();}
  fail("unexpected token");
 }
 Json parse_array(unsigned depth){
  ++pos;
  Json out=Json::array();
  skip_space();
  if(pos<input.size()&&input[pos]==']'){++pos;return out;}
  while(true){
   out.items.push_back(parse_value(depth+1));
   skip_space();
   if(pos>=input.size())fail("unterminated array");
   char c=input[pos++];
   if(c==']')return out;
   if(c!=',')fail("expected comma or closing bracket");
  }
 }
 Json parse_object(unsigned depth){
  ++pos;
  Json out=Json::object();
  skip_space();
  if(pos<input.size()&&input[pos]=='}'){++pos;return out;}
  while(true){
   skip_space();
   if(pos>=input.size()||input[pos]!='"')fail("expected object key");
   std::string key=parse_string();
   if(out.has(key))fail("duplicate object key: "+key);
   skip_space();
   if(take()!=':')fail("expected colon");
   Json value=parse_value(depth+1);
   out.fields.emplace_back(std::move(key),std::move(value));
   skip_space();
   if(pos>=input.size())fail("unterminated object");
   char c=input[pos++];
   if(c=='}')return out;
   if(c!=',')fail("expected comma or closing brace");
  }
 }
};
inline void write_json_string(std::string& out,std::string_view value){
 static constexpr char hex[]="0123456789abcdef";
 out.push_back('"');
 for(unsigned char c:value){
  if(c=='"'||c=='\\'){out.push_back('\\');out.push_back(static_cast<char>(c));}
  else if(c=='\b')out+="\\b";
  else if(c=='\f')out+="\\f";
  else if(c=='\n')out+="\\n";
  else if(c=='\r')out+="\\r";
  else if(c=='\t')out+="\\t";
  else if(c<0x20){out+="\\u00";out.push_back(hex[c>>4]);out.push_back(hex[c&15]);}
  else out.push_back(static_cast<char>(c));
 }
 out.push_back('"');
}
inline void write_json_value(std::string& out,const Json& value){
 switch(value.kind){
  case Json::Kind::Null:out+="null";break;
  case Json::Kind::Bool:out+=value.boolean?"true":"false";break;
  case Json::Kind::Number:out+=value.text;break;
  case Json::Kind::String:write_json_string(out,value.text);break;
  case Json::Kind::Array:
   out.push_back('[');
   for(std::size_t i=0;i<value.items.size();++i){
    if(i)out.push_back(',');
    write_json_value(out,value.items[i]);
   }
   out.push_back(']');
   break;
  case Json::Kind::Object:
   out.push_back('{');
   for(std::size_t i=0;i<value.fields.size();++i){
    if(i)out.push_back(',');
    write_json_string(out,value.fields[i].first);
    out.push_back(':');
    write_json_value(out,value.fields[i].second);
   }
   out.push_back('}');
   break;
 }
}
}

inline Json parse_json(std::string_view input){
 if(input.size()>detail::JsonParser::kMaxInput)throw std::invalid_argument("JSON input too large");
 detail::JsonParser parser{input};
 Json value=parser.parse_value(0);
 parser.skip_space();
 if(parser.pos!=input.size())parser.fail("trailing content");
 return value;
}
inline std::string write_json(const Json& value){
 std::string out;
 detail::write_json_value(out,value);
 return out;
}
inline std::int64_t json_integer(const Json& value,const std::string& label,std::int64_t minimum,std::int64_t maximum){
 if(value.kind!=Json::Kind::Number)throw std::invalid_argument(label+" must be an integer");
 std::int64_t out=0;
 auto result=std::from_chars(value.text.data(),value.text.data()+value.text.size(),out);
 if(result.ec!=std::errc()||result.ptr!=value.text.data()+value.text.size()||out<minimum||out>maximum)
  throw std::invalid_argument(label+" is out of range");
 return out;
}
inline double json_number(const Json& value,const std::string& label){
 if(value.kind!=Json::Kind::Number)throw std::invalid_argument(label+" must be a number");
 double out=0;
 auto result=std::from_chars(value.text.data(),value.text.data()+value.text.size(),out);
 if(result.ec!=std::errc()||result.ptr!=value.text.data()+value.text.size()||!std::isfinite(out))
  throw std::invalid_argument(label+" is not a finite number");
 return out;
}
inline bool json_bool(const Json& value,const std::string& label){
 if(value.kind!=Json::Kind::Bool)throw std::invalid_argument(label+" must be a boolean");
 return value.boolean;
}
inline const std::string& json_string(const Json& value,const std::string& label){
 if(value.kind!=Json::Kind::String)throw std::invalid_argument(label+" must be a string");
 return value.text;
}
inline void json_check_keys(const Json& value,std::initializer_list<std::string_view> allowed,const std::string& label){
 if(value.kind!=Json::Kind::Object)throw std::invalid_argument(label+" must be an object");
 for(const auto& [key,unused]:value.fields){
  (void)unused;bool known=false;
  for(auto name:allowed)if(key==name){known=true;break;}
  if(!known)throw std::invalid_argument("unknown "+label+" field: "+key);
 }
}
}

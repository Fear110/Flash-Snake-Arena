#pragma once
#include "snake.hpp"
#include <sstream>
#include <iomanip>
namespace wire {
using namespace snake;
inline void put(std::ostream& o,const std::vector<Pos>& v){o<<' '<<v.size();for(auto p:v)o<<' '<<p.x<<' '<<p.y;}
inline void get(std::istream& in,std::vector<Pos>& v){int n=0;in>>n;v.resize(n);for(auto& p:v)in>>p.x>>p.y;}
inline std::string encode(const State& s){
 std::ostringstream o;o<<s.size<<' '<<s.turn<<' '<<s.limit<<' '<<s.done;
 for(auto& row:s.land)o<<' '<<row;
 put(o,s.walls);put(o,s.food);put(o,s.neutral);o<<' '<<s.players.size();
 for(auto& p:s.players){o<<' '<<p.id<<' '<<p.hp<<' '<<p.kills<<' '<<p.death<<' '<<p.alive<<' '<<int(p.dir)<<' '<<std::quoted(p.reason);put(o,p.body);}
 o<<' '<<s.events.size();for(auto& e:s.events)o<<' '<<std::quoted(e);return o.str();
}
inline State decode(const std::string& line,int& ms){
 State s{};std::istringstream in(line);in>>s.me>>ms>>s.size>>s.turn>>s.limit>>s.done;
 s.land.resize(s.size);for(auto& row:s.land)in>>row;get(in,s.walls);get(in,s.food);get(in,s.neutral);
 int n=0;in>>n;s.players.resize(n);for(auto& p:s.players){int d=0;in>>p.id>>p.hp>>p.kills>>p.death>>p.alive>>d>>std::quoted(p.reason);p.dir=Dir(d);get(in,p.body);}
 in>>n;s.events.resize(n);for(auto& e:s.events)in>>std::quoted(e);if(!in)throw std::runtime_error("bad state");return s;
}
}

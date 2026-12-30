// Replay sealed effective orders only. No bot launches, no clock, no map files.
// Input: seed n size, land, walls, spawns, then n direction values per turn.
#include "wire.hpp"
#include <iostream>
using namespace snake;

int main(){
    unsigned seed;
    int count, walls;
    State s;
    if(!(std::cin>>seed>>count>>s.size) || (count!=2 && count!=4 && count!=8)
       || s.size<11 || s.size>100) return 2;
    std::mt19937 rng(seed);
    s.land.resize(s.size);
    for(auto& row:s.land){
        if(!(std::cin>>row) || int(row.size())!=s.size || row.find_first_not_of("01")!=std::string::npos)return 2;
    }
    if(!(std::cin>>walls) || walls<0 || walls>s.size*s.size)return 2;
    s.walls.resize(walls);
    for(auto& pos:s.walls)if(!(std::cin>>pos.x>>pos.y))return 2;
    for(int i=0;i<count;++i){
        Player p; Pos head; int d;
        if(!(std::cin>>head.x>>head.y>>d) || d<0 || d>3 || !s.is_land(head))return 2;
        p.id=i;p.dir=Dir(d);
        for(int j=0;j<3;++j){p.body.push_back(head);head=move(head,opposite(p.dir));}
        s.players.push_back(p);
    }
    refill(s,rng);
    std::cout<<wire::encode(s)<<'\n';
    while(!s.done){
        std::vector<Dir> orders(count);
        for(auto& dir:orders){
            int d;
            if(!(std::cin>>d) || d<0 || d>3)return 3;
            dir=Dir(d);
        }
        s=simulate(s,orders,rng);
        std::cout<<wire::encode(s)<<'\n';
    }
    std::string extra;
    return (std::cin>>extra)?4:0;
}

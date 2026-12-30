#include "wire.hpp"
#include <iostream>
#include <memory>
#include "process.hpp"
using namespace snake;
// Audit mode only: separate tagged records on stdout, no changes to SDK input,
// wire frames or fault lines. Hex preserves even non-UTF8 invalid replies.
static std::string reply_hex(const std::string& reply) {
 static constexpr char digits[]="0123456789abcdef";
 std::string text="x";
 for(unsigned char c:reply){text+=digits[c>>4];text+=digits[c&15];}
 return text;
}
int main(int argc,char** argv){
 bool audited=argc==2 && std::string(argv[1])=="--audit-v1";
 if(argc!=1 && !audited)return 2;
 unsigned seed;int count,ms;State s;
 if(!(std::cin>>seed>>count>>ms>>s.size)||count<2||count>8||s.size<11||s.size>100)return 2;
 std::mt19937 rng(seed);s.land.resize(s.size);for(auto& row:s.land)std::cin>>row;wire::get(std::cin,s.walls);
 std::vector<std::unique_ptr<BotProcess>> bots(count);
 std::vector<std::string> paths(count);
 std::vector<bool> retry(count,false);
 for(int i=0;i<count;i++){
  Player p;p.id=i;Pos q;int d;std::cin>>q.x>>q.y>>d;p.dir=Dir(d);
  for(int j=0;j<3;j++){p.body.push_back(q);q=move(q,opposite(p.dir));}
  s.players.push_back(p);
 }
 for(int i=0;i<count;++i){
  auto& path=paths[i];std::getline(std::cin>>std::ws,path);
  if(!path.empty()&&path.back()=='\r')path.pop_back();
  bots[i]=std::make_unique<BotProcess>(path);
 }
 refill(s,rng);std::string raw=wire::encode(s);std::cout<<raw<<'\n';
 while(!s.done){
  std::vector<Dir> orders(count);int budget=s.turn?ms:2000;
  for(const Player& p:s.players){int i=p.id;orders[i]=p.dir;
   std::string status=p.alive?"retired":"dead",answer;
   long long cpu_us=-1,wall_us=-1;
   bool replied=false;
   if(p.alive && bots[i]){
    auto request=std::to_string(i)+" "+std::to_string(budget)+" "+raw;
    using Clock=std::chrono::steady_clock;
    auto start=audited?Clock::now():Clock::time_point{};
    try{
     answer=bots[i]->ask(request,budget,s.turn?2000:4000);replied=true;
     if(answer.size()!=1||answer[0]<'0'||answer[0]>'3')throw std::runtime_error("invalid_output");
     Dir d=Dir(answer[0]-'0');
     if(d==opposite(p.dir))status="reverse";
     else {orders[i]=d;status="ok";}
    }catch(const std::exception& e){status=e.what();}
    if(audited){
     wall_us=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count();
     cpu_us=bots[i]->last_cpu_us();
    }
    if(status!="ok"){
     // A late reply can never satisfy another turn: ask already killed and
     // reaped the timed-out process; reset closes both of its private pipes.
     // orders[i] is still the previous *effective* direction, not the reply.
     if(status=="cpu_timeout" && s.turn>0 && ms==10){
      status="cpu_timeout_retry";
      retry[i]=true;
     }
     std::cerr<<s.turn<<' '<<i<<' '<<status<<'\n';
     if(status!="reverse")bots[i].reset();
    }
   }
   if(audited)std::cout<<"@1 "<<s.turn<<' '<<i<<' '<<status<<' '<<int(orders[i])<<' '
                         <<cpu_us<<' '<<wall_us<<' '<<(replied?reply_hex(answer):"-")<<'\n';
  }
  s=simulate(s,orders,rng);raw=wire::encode(s);std::cout<<raw<<'\n';
  // Restart only a surviving seat. Keep the same game clock and regular
  // per-turn limit; there is no second 2000 ms initialization allowance.
  if(!s.done)for(int i=0;i<count;++i)if(retry[i]){
   retry[i]=false;
   if(s.players[i].alive)bots[i]=std::make_unique<BotProcess>(paths[i],true);
  }
 }
}

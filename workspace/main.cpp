#include "wire.hpp"
#include <iostream>
#include <windows.h>
static double cpu(){FILETIME c,e,k,u; GetProcessTimes(GetCurrentProcess(),&c,&e,&k,&u); auto ms=[](FILETIME t){return (4294967296.*t.dwHighDateTime+t.dwLowDateTime)/10000.;};return ms(k)+ms(u);}
static double until;
double snake::budget_left(){return until-cpu();}
int main(){
 std::ios::sync_with_stdio(false);std::cin.tie(nullptr);
 std::string line;
 while(std::getline(std::cin,line)){
  double begin=cpu(); int ms; auto state=wire::decode(line,ms);until=begin+ms;
  auto command=decide(state);std::cout<<int(command)<<std::endl;
 }
}

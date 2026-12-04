#include "ground_plan.h"
#include <cassert>
#include <iostream>
int main(){using namespace CaptainLogistics;int count=0;
 for(int code=1;code<=MaxCode;++code){auto j=DecodeJob(code);if(!j)continue;
 for(int st=1;st<=24;++st){if(!ValidStage(*j,st))continue;
 LogisticsABI::View v{};v.ready=v.landed=1;v.ship=17;v.location=19;v.marker=Encode({*j,st});
 bool load=st<=10,unload=st>=12&&st<=21;v.port=load?j->origin:j->destination;
 std::uint32_t phase=99,mask=99;assert(GroundPlan(v,phase,mask));
 if(load||unload){assert(phase==(load?1u:2u));assert(mask==7||mask==31);v.port=(v.port+1)%PortCount;assert(GroundPlan(v,phase,mask)&&!phase&&!mask);v.port=load?j->origin:j->destination;v.ready=0;assert(!GroundPlan(v,phase,mask));v.ready=1;v.landed=0;assert(GroundPlan(v,phase,mask)&&!mask);v.landed=1;v.fault=1;assert(GroundPlan(v,phase,mask)&&!mask);count+=5;}else{assert(!phase&&!mask);++count;}
 }}
 LogisticsABI::View active{};active.ready=active.landed=1;active.ship=1;active.location=1;active.port=0;
 const int code=OfferCode(0,1,1,0);std::uint32_t phase=0,mask=0;
 for(int stage: {1,2,3,11}){active.marker=code*Stages+stage;assert(GroundPlan(active,phase,mask));assert(mask==(stage<=2?31u:stage==3?7u:0u));++count;}
 active.port=1;for(int stage: {12,13,14,22,23,24}){active.marker=code*Stages+stage;assert(GroundPlan(active,phase,mask));assert(mask==(stage<=13?7u:stage==14?31u:0u));++count;}
 LogisticsABI::View v{};std::uint32_t p=9,m=9;assert(!GroundPlan(v,p,m));v.marker=0;assert(GroundPlan(v,p,m)&&!m);count+=2;
 std::cout<<count<<" ground scene policy checks passed\n";
}

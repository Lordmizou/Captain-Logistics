#include "captain_logistics_policy.h"
#include <iostream>
#include <cstdlib>
using namespace CaptainLogistics;
int main(){
 int tests=0; auto check=[&](bool v){++tests;if(!v){std::cerr<<"failed check "<<tests<<"\n";std::abort();}};
 Observation o; o.ready=true;o.ship=42;o.location=100;o.port=0;o.landed=true;o.marker=0;o.completed=0;o.shipCredits=5;o.playerCredits=500;o.cargo={0,0,0};o.capacity=1000;o.used=100;
 check(MatchPort("New Atlantis","Jemison")==0);check(MatchPort("New Atlantis","Mars")==-1);check(MatchPort("Spaceport","Jemison")==-1);check(MatchPort("Gagarin Landing","Gagarin")==1);
 auto board=Board(o);check(board.size()==63);check(std::count_if(board.begin(),board.end(),[](auto j){return j.local;})==9);check(board.front().destination==1);check(board[9].destination==3);
 for(int origin=0;origin<PortCount;++origin)for(int dest=0;dest<PortCount;++dest)for(int g=0;g<GoodsCount;++g){
  auto old=DecodeJob(Code(origin,dest,g));if(origin==dest){check(!old);for(int tier=0;tier<Tiers;++tier)check(!DecodeJob(OfferCode(origin,dest,g,tier)));continue;}
  check(old&&old->tier==-1&&old->units==Goods[g].units&&old->origin==origin&&old->destination==dest&&old->good==g);
  for(int st=1;st<=24;++st){auto n=Encode({*old,st});auto back=Decode(n);check(back&&back->job.code==old->code&&back->stage==st);const int expected=st<=10?(st-1)*old->units/10:st==11?old->units:st<=21?(22-st)*old->units/10:0;check(Expected(*back)==expected);}
  int lastMass=0,lastPay=0,lastTime=0;
  for(int tier=0;tier<Tiers;++tier){auto j=DecodeJob(OfferCode(origin,dest,g,tier));check(j&&j->tier==tier&&j->origin==origin&&j->destination==dest&&j->good==g);check(j->units>lastMass&&j->reward>lastPay&&Duration(*j)>lastTime);lastMass=j->units;lastPay=j->reward;lastTime=Duration(*j);
   for(int st=0;st<Stages;++st){auto back=Decode(Encode({*j,st}));check(bool(back)==ValidStage(*j,st));if(back)check(back->job.code==j->code&&back->stage==st);}
  }
 }
 for(int orig=0;orig<PortCount;++orig){o.port=orig;o.marker=0;o.cargo={0,0,0};o.used=100;o.completed=0;auto offers=Board(o);check(offers.size()==63);for(auto j:offers){Observation x=o;auto accepted=Prepare(x,Kind::Accept,j.code);check(bool(accepted));x.marker=accepted->nextMarker;Timer timer;int total=0;
  for(int step=0;step<3;++step){check(ManifestMatches(x));check(Automatic(x)==Kind::LoadBatch);auto s=Decode(x.marker);check(Expected(*s)==step*j.units/3);check(timer.Remaining(*s)==(step<=1?Duration(j):Duration(j)/2));const int wait=WaitSeconds(*s);if(!wait)check(timer.Advance(x,Kind::LoadBatch,0));for(int sec=1;sec<=wait;++sec){check(timer.Advance(x,Kind::LoadBatch,1)==(sec==wait));++total;}
   auto p=Prepare(x,Kind::LoadBatch);check(p&&p->delta==(step+1)*j.units/3-step*j.units/3);x.cargo[j.good]+=p->delta;x.used+=p->delta;x.marker=p->nextMarker;timer.Reset();}
  check(total==Duration(j)&&Decode(x.marker)->stage==11);x.port=-1;x.landed=false;check(Automatic(x)==Kind::None);check(!Prepare(x,Kind::Pay));x.port=orig;x.landed=true;check(!Prepare(x,Kind::BeginUnload));x.port=j.destination;x.location=200;auto unload=Prepare(x,Kind::BeginUnload);check(bool(unload));x.marker=unload->nextMarker;total=0;
  for(int step=0;step<3;++step){check(ManifestMatches(x));check(Automatic(x)==Kind::UnloadBatch);check(!Prepare(x,Kind::Pay));auto s=Decode(x.marker);check(Expected(*s)==j.units-step*j.units/3);const int wait=WaitSeconds(*s);if(!wait)check(timer.Advance(x,Kind::UnloadBatch,0));for(int sec=1;sec<=wait;++sec){check(timer.Advance(x,Kind::UnloadBatch,1)==(sec==wait));++total;}auto p=Prepare(x,Kind::UnloadBatch);check(p&&p->delta==step*j.units/3-(step+1)*j.units/3);x.cargo[j.good]+=p->delta;x.used+=p->delta;x.marker=p->nextMarker;timer.Reset();}
  check(total==Duration(j)&&Decode(x.marker)->stage==22&&x.cargo[j.good]==0);auto pay=Prepare(x,Kind::Pay);check(pay&&pay->reward==j.reward);x.marker=pay->nextMarker;check(Decode(x.marker)->stage==23);check(!Prepare(x,Kind::Pay)&&Automatic(x)==Kind::None);x.shipCredits+=pay->reward;++x.marker;++x.completed;check(!Prepare(x,Kind::Pay));auto archive=Prepare(x,Kind::Archive);check(archive&&archive->nextMarker==0);x.marker=0;check(ManifestMatches(x));x.port=orig;check(bool(Prepare(x,Kind::Accept,j.code))); // exact same shipment repeatable after archive
 }}
 o.port=0;o.marker=0;o.used=990;check(Board(o).empty());o.used=100;auto j=Board(o).front();o.marker=Prepare(o,Kind::Accept,j.code)->nextMarker;check(!Prepare(o,Kind::Accept,j.code));o.cargo[j.good]=1;check(!ManifestMatches(o)&&Automatic(o)==Kind::None);o.cargo[j.good]=0;check(ManifestMatches(o));o.port=1;check(!Prepare(o,Kind::LoadBatch));o.port=0;o.docked=true;check(Automatic(o)==Kind::None);o.docked=false;o.used=1000;check(!Prepare(o,Kind::LoadBatch));o.used=100;
 auto first=Prepare(o,Kind::LoadBatch);check(bool(first));o.cargo[j.good]+=first->delta;o.marker=first->nextMarker;o.used+=first->delta;Timer t;check(!t.Advance(o,Kind::LoadBatch,600));check(t.elapsed==0);for(int i=1;i<Duration(j)/2;++i)check(!t.Advance(o,Kind::LoadBatch,1));check(t.Advance(o,Kind::LoadBatch,1));auto abort=Prepare(o,Kind::Abort);check(abort&&abort->nextMarker==0&&abort->delta==-first->delta);o.ready=false;check(!Prepare(o,Kind::Abort));check(!Valid(o));
 // Original save format: an unfinished ten-step contract is still executable.
 o.ready=true;o.port=0;o.used=100;auto legacy=*DecodeJob(Code(0,1,1));o.marker=Encode({legacy,6});o.cargo={0,40,0};check(ManifestMatches(o));check(Prepare(o,Kind::LoadBatch)->delta==8);check(WaitSeconds(*Decode(o.marker))==12);check(Timer{}.Remaining(*Decode(o.marker))==60);
 std::cout<<"Captain Logistics: "<<tests<<" policy checks passed.\n";
}

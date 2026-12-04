#include "captain_logistics_policy.h"
#include <cassert>
#include <iostream>
using namespace CaptainLogistics;
int main(){
 int tests=0; auto check=[&](bool v){if(!v){std::cerr<<"failed check "<<tests<<"\n";std::abort();}++tests;};
 Observation o; o.ready=true;o.ship=42;o.location=100;o.port=0;o.landed=true;o.marker=0;o.completed=0;o.shipCredits=5;o.playerCredits=500;o.cargo={0,0,0};o.capacity=610;o.used=100;
 check(MatchPort("New Atlantis","Jemison")==0);check(MatchPort("New Atlantis","Mars")==-1);check(MatchPort("Spaceport","Jemison")==-1);check(MatchPort("Gagarin Landing","Gagarin")==1);
 auto board=Board(o);check(board.size()==4);check(std::count_if(board.begin(),board.end(),[](auto j){return j.local;})==3);
 for(int origin=0;origin<PortCount;++origin)for(int dest=0;dest<PortCount;++dest)for(int g=0;g<GoodsCount;++g){auto j=DecodeJob(Code(origin,dest,g));if(origin==dest){check(!j);continue;}check(j&&j->origin==origin&&j->destination==dest&&j->good==g);for(int st=1;st<=24;++st){auto n=Encode({*j,st});auto back=Decode(n);check(back&&back->job.code==j->code&&back->stage==st);}}
 for(int orig=0;orig<PortCount;++orig){o.port=orig;o.marker=0;o.cargo={0,0,0};o.used=100;o.completed=0;auto offers=Board(o);check(!offers.empty());for(auto j:offers){Observation x=o;auto accepted=Prepare(x,Kind::Accept,j.code);check(bool(accepted));x.marker=accepted->nextMarker;Timer timer;int total=0;
  for(int step=0;step<10;++step){check(ManifestMatches(x));check(Automatic(x)==Kind::LoadBatch);auto s=Decode(x.marker);check(Expected(*s)==step*j.units/10);check(timer.Remaining(*s)==(10-step)*12);for(int sec=1;sec<=12;++sec){check(timer.Advance(x,Kind::LoadBatch,1)==(sec==12));++total;}
   auto p=Prepare(x,Kind::LoadBatch);check(p&&p->delta==j.units/10);x.cargo[j.good]+=p->delta;x.used+=p->delta;x.marker=p->nextMarker;timer.Reset();}
  check(total==120&&Decode(x.marker)->stage==11);x.port=-1;x.landed=false;check(Automatic(x)==Kind::None);check(!Prepare(x,Kind::Pay));x.port=orig;x.landed=true;check(!Prepare(x,Kind::BeginUnload));x.port=j.destination;x.location=200;auto unload=Prepare(x,Kind::BeginUnload);check(bool(unload));x.marker=unload->nextMarker;total=0;
  for(int step=0;step<10;++step){check(ManifestMatches(x));check(Automatic(x)==Kind::UnloadBatch);check(!Prepare(x,Kind::Pay));for(int sec=1;sec<=12;++sec){check(timer.Advance(x,Kind::UnloadBatch,1)==(sec==12));++total;}auto p=Prepare(x,Kind::UnloadBatch);check(p&&p->delta==-j.units/10);x.cargo[j.good]+=p->delta;x.used+=p->delta;x.marker=p->nextMarker;timer.Reset();}
  check(total==120&&Decode(x.marker)->stage==22&&x.cargo[j.good]==0);auto pay=Prepare(x,Kind::Pay);check(pay&&pay->reward==j.reward);x.marker=pay->nextMarker;check(Decode(x.marker)->stage==23);check(!Prepare(x,Kind::Pay)&&Automatic(x)==Kind::None);x.shipCredits+=pay->reward;++x.marker;++x.completed;check(!Prepare(x,Kind::Pay));auto archive=Prepare(x,Kind::Archive);check(archive&&archive->nextMarker==0);x.marker=0;check(ManifestMatches(x));
 }}
 o.port=0;o.marker=0;o.used=599;check(Board(o).empty());o.used=100;auto j=Board(o).front();o.marker=Prepare(o,Kind::Accept,j.code)->nextMarker;check(!Prepare(o,Kind::Accept,j.code));o.cargo[j.good]=1;check(!ManifestMatches(o)&&Automatic(o)==Kind::None);o.cargo[j.good]=0;check(ManifestMatches(o));o.port=1;check(!Prepare(o,Kind::LoadBatch));o.port=0;o.docked=true;check(Automatic(o)==Kind::None);o.docked=false;o.used=610;check(!Prepare(o,Kind::LoadBatch));o.used=100;Timer t;check(!t.Advance(o,Kind::LoadBatch,600));check(t.elapsed==0);for(int i=0;i<11;++i)check(!t.Advance(o,Kind::LoadBatch,1));check(t.Advance(o,Kind::LoadBatch,1));auto abort=Prepare(o,Kind::Abort);check(abort&&abort->nextMarker==0);o.ready=false;check(!Prepare(o,Kind::Abort));check(!Valid(o));
 std::cout<<"Captain Logistics: "<<tests<<" checks passed.\n";
}

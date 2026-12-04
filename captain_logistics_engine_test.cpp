#include "logistics_engine.h"
#include "logistics_layout.h"
#include <iostream>
#include <cstdlib>
using namespace CaptainLogistics;
struct Fake {
    Observation o;
    int captures=0,probes=0,writes=0,pays=0,notifications=0,loads=0,unloads=0;
    bool safe=true,current=true,fail=false;
    Fake(){o.ready=true;o.landed=true;o.ship=42;o.location=100;o.port=0;o.marker=0;o.completed=0;o.shipCredits=0;o.playerCredits=100;o.cargo={0,0,0};o.capacity=1000;o.used=100;}
    bool Current(std::uint64_t){return current;}
    bool Safe(std::uint64_t){return safe&&current;}
    int Probe(std::uint64_t){++probes;return o.marker;}
    Observation Capture(std::uint64_t){++captures;return o;}
    EngineResult Execute(const Observation& observed,const Plan& plan,std::uint64_t){
        ++writes;auto p=Prepare(o,plan.kind,plan.job);if(fail||!p||!SamePlan(*p,plan)||observed.marker!=o.marker)return {false,"test fault"};
        if(plan.kind==Kind::LoadBatch)++loads;
        if(plan.kind==Kind::UnloadBatch)++unloads;
        if(plan.delta){o.cargo[plan.good]+=plan.delta;o.used+=plan.delta;}
        o.marker=plan.nextMarker;
        if(plan.kind==Kind::Pay){++pays;o.shipCredits+=plan.reward;++o.completed;++o.marker;}
        return {true,"verified"};
    }
    void Notify(const std::string&){++notifications;}
};
int main(){
    int checks=0;auto check=[&](bool ok){++checks;if(!ok){std::cerr<<"failed check "<<checks<<"\n";std::abort();}};
    Fake b;Engine<Fake> e(b);double t=1;std::uint64_t epoch=1;
    auto tick=[&](int seconds){for(int i=0;i<seconds;++i)e.Dispatch(LogisticsABI::Tick,epoch,0,++t);};
    auto cmd=[&](LogisticsABI::Op op,int job=0){e.Dispatch(op,epoch,job,t);};
    cmd(LogisticsABI::Reset);tick(60);check(b.probes==1&&b.captures==0&&b.writes==0);
    cmd(LogisticsABI::Refresh);auto j=Board(b.o).front();check(e.View().ready&&j.local&&j.units==20);
    cmd(LogisticsABI::Accept,j.code);check(b.o.marker==Encode({j,1})&&e.Remaining()==120);
    tick(1);check(b.o.cargo[j.good]==6&&b.loads==1);tick(59);check(b.o.cargo[j.good]==6&&b.loads==1);tick(1);check(b.o.cargo[j.good]==13&&b.loads==2);
    b.safe=false;tick(90);check(b.o.cargo[j.good]==13);b.safe=true;tick(60);check(b.o.cargo[j.good]==20&&Decode(b.o.marker)->stage==11&&b.loads==3);
    b.o.port=-1;b.o.landed=false;int reads=b.captures;tick(40);check(b.pays==0&&b.o.cargo[j.good]==20&&b.captures-reads<=9);
    b.o.landed=true;b.o.port=j.origin;tick(40);check(b.pays==0&&Decode(b.o.marker)->stage==11);
    b.o.port=j.destination;b.o.location=200;tick(5);check(Decode(b.o.marker)->stage==12||Decode(b.o.marker)->stage==13);if(Decode(b.o.marker)->stage==12)tick(1);
    check(b.o.cargo[j.good]==14&&b.unloads==1);tick(60);check(b.o.cargo[j.good]==7&&b.pays==0&&b.unloads==2);
    ++epoch;cmd(LogisticsABI::Reset);tick(1);check(b.o.cargo[j.good]==7&&e.View().marker==b.o.marker);tick(60);check(b.o.cargo[j.good]==0&&b.pays==1&&b.o.shipCredits==j.reward&&b.o.playerCredits==100&&Decode(b.o.marker)->stage==24&&b.unloads==3);
    tick(90);check(b.pays==1);++epoch;cmd(LogisticsABI::Reset);tick(120);check(b.pays==1);
    cmd(LogisticsABI::Archive);check(b.o.marker==0&&b.o.completed==1);reads=b.captures;tick(60);check(b.captures==reads);
    auto second=Board(b.o).front();cmd(LogisticsABI::Accept,second.code);b.fail=true;tick(1);check(e.Fault()&&b.o.cargo[second.good]==0);int writes=b.writes;tick(100);check(b.writes==writes);b.fail=false;cmd(LogisticsABI::Resume);tick(1);check(!e.Fault()&&b.o.cargo[second.good]==second.units/3);
    auto origShip=b.o.ship;b.o.ship=99;tick(50);check(b.o.cargo[second.good]==second.units/3&&!e.View().ready);b.o.ship=origShip;
    cmd(LogisticsABI::Abort);check(b.o.marker==0&&b.o.cargo[second.good]==0&&b.pays==1);
    b.o.marker=Encode({second,23});++epoch;cmd(LogisticsABI::Reset);tick(100);cmd(LogisticsABI::Resume);tick(100);check(b.pays==1&&Decode(b.o.marker)->stage==23);
    b.current=false;reads=b.captures;tick(20);check(b.captures==reads&&b.pays==1);
    // A verified parked operation can continue while the player is elsewhere.
    // A long unsafe gap never emits inventory writes and catches up one batch per tick.
    {
        Fake f;Engine<Fake> x(f);double n=1;const std::uint64_t ep=22;
        auto send=[&](LogisticsABI::Op op,int job=0){x.Dispatch(op,ep,job,n);};
        auto advance=[&](double delta){n+=delta;send(LogisticsABI::Tick);};
        send(LogisticsABI::Reset);send(LogisticsABI::Refresh);
        auto job=Board(f.o).front();send(LogisticsABI::Accept,job.code);advance(1);check(f.loads==1);
        f.safe=false;advance(150);check(f.loads==1&&f.o.cargo[job.good]==6);
        f.safe=true;advance(1);check(f.loads==2);advance(1);check(f.loads==3&&Decode(f.o.marker)->stage==11);
        f.o.port=job.destination;f.o.location=222;advance(5);advance(1);check(f.unloads==1);
        f.o.ready=false;advance(150);check(f.unloads==1&&f.pays==0);
        f.o.ready=true;advance(2);check(f.unloads==2&&f.pays==0);advance(1);check(f.unloads==3&&f.pays==1);
    }
    {
        Fake f;Engine<Fake> x(f);double n=1;const std::uint64_t ep=23;
        auto send=[&](LogisticsABI::Op op,int job=0){x.Dispatch(op,ep,job,n);};
        auto advance=[&](double delta){n+=delta;send(LogisticsABI::Tick);};
        send(LogisticsABI::Reset);send(LogisticsABI::Refresh);
        auto job=Board(f.o).front();send(LogisticsABI::Accept,job.code);advance(1);check(f.loads==1);
        for(int i=0;i<20;++i)advance(1);
        f.o.landed=false;f.o.port=-1;advance(1);advance(180);check(f.loads==1);
        f.o.landed=true;f.o.port=job.origin;advance(1);check(f.loads==1);
        for(int i=0;i<39;++i){advance(1);}
        check(f.loads==1);advance(1);check(f.loads==2);
    }
    // UI: bounded tile grids and reachability of every available offer.
    Fake pageFake;
    auto tileSafe=[](const auto& blocks){return std::none_of(blocks.begin(),blocks.end(),[](const auto& b){return b.kind==LogisticsABI::Graphic||b.fraction>=0;});};
    auto linkCount=[](const auto& blocks){return std::count_if(blocks.begin(),blocks.end(),[](const auto& b){return b.kind==LogisticsABI::Link;});};
    auto has=[](const auto& blocks,const std::string& target){return std::any_of(blocks.begin(),blocks.end(),[&](const auto& b){return b.target==target;});};
    for(int port=0;port<PortCount;++port){
        pageFake.o.port=port;
        auto offers=Board(pageFake.o);auto home=MakeFreightPage("@cc:freight-home",pageFake.o,false,0,"");check(tileSafe(home)&&linkCount(home)==5);
        for(int p=0;p<2;++p){auto blocks=MakeFreightPage(BoardPage(p),pageFake.o,false,0,"");check(tileSafe(blocks)&&linkCount(blocks)<=7&&blocks.size()<=LogisticsABI::MaxBlocks);}
        for(const auto& offer:offers){
            check(has(MakeFreightPage(BoardPage(0),pageFake.o,false,0,""),RoutePage(offer.destination,0))||has(MakeFreightPage(BoardPage(1),pageFake.o,false,0,""),RoutePage(offer.destination,0)));
            bool found=false;for(int p=0;p<3;++p){auto route=MakeFreightPage(RoutePage(offer.destination,p),pageFake.o,false,0,"");check(tileSafe(route)&&linkCount(route)<=6);found|=has(route,"@cc:freight-detail:"+std::to_string(offer.code));}check(found);
            auto detail=MakeFreightPage("@cc:freight-detail:"+std::to_string(offer.code),pageFake.o,false,0,"");check(tileSafe(detail)&&has(detail,"@cc:freight-accept:"+std::to_string(offer.code)));
        }
        auto shipment=offers.front();
        for(int stage=1;stage<=24;++stage){if(!ValidStage(shipment,stage))continue;
            pageFake.o.marker=Encode({shipment,stage});pageFake.o.cargo={0,0,0};pageFake.o.cargo[shipment.good]=Expected({shipment,stage});
            auto page=MakeFreightPage("@cc:freight-active",pageFake.o,false,120,"");check(page.size()<=LogisticsABI::MaxBlocks&&std::any_of(page.begin(),page.end(),[&](const auto& block){return block.kind==LogisticsABI::Graphic&&block.fill>=0&&block.fill<=1&&block.stage==stage;}));
        }
        pageFake.o.marker=0;pageFake.o.cargo={0,0,0};
    }
    auto hold=MakeFreightPage("@cc:freight-manifest",pageFake.o,false,0,"");check(std::any_of(hold.begin(),hold.end(),[](const auto& x){return x.kind==LogisticsABI::Graphic&&x.fill==.1f;}));
    check(MakeFreightPage("@cc:freight-detail:route:999:0",pageFake.o,false,0,"").size()==3);
    std::cout<<"Captain Logistics engine: "<<checks<<" end-to-end simulated checks passed.\n";
}

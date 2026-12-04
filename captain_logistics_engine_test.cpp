#include "logistics_engine.h"
#include "logistics_layout.h"
#include <iostream>
#include <cstdlib>
using namespace CaptainLogistics;
struct Fake {
    Observation o;
    int captures=0,probes=0,writes=0,pays=0,notifications=0;
    bool safe=true,current=true,fail=false;
    Fake(){o.ready=true;o.landed=true;o.ship=42;o.location=100;o.port=0;o.marker=0;o.completed=0;o.shipCredits=0;o.playerCredits=100;o.cargo={0,0,0};o.capacity=610;o.used=100;}
    bool Current(std::uint64_t){return current;}
    bool Safe(std::uint64_t){return safe&&current;}
    int Probe(std::uint64_t){++probes;return o.marker;}
    Observation Capture(std::uint64_t){++captures;return o;}
    EngineResult Execute(const Observation& observed,const Plan& plan,std::uint64_t){
        ++writes;auto p=Prepare(o,plan.kind,plan.job);if(fail||!p||!SamePlan(*p,plan)||observed.marker!=o.marker)return {false,"test fault"};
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
    e.Dispatch(LogisticsABI::Reset,epoch,0,t);tick(60);check(b.probes==1&&b.captures==0&&b.writes==0);
    e.Dispatch(LogisticsABI::Refresh,epoch,0,t);auto j=Board(b.o).front();check(e.View().ready&&j.local);
    e.Dispatch(LogisticsABI::Accept,epoch,j.code,t);check(b.o.marker==Encode({j,1})&&e.Remaining()==120);
    tick(11);check(b.o.cargo[j.good]==0);tick(1);check(b.o.cargo[j.good]==j.units/10);tick(48);check(b.o.cargo[j.good]==j.units/2);
    b.safe=false;tick(90);check(b.o.cargo[j.good]==j.units/2);b.safe=true;tick(60);check(b.o.cargo[j.good]==j.units&&Decode(b.o.marker)->stage==11);
    b.o.port=-1;b.o.landed=false;tick(40);check(b.pays==0&&b.o.cargo[j.good]==j.units);
    b.o.landed=true;b.o.port=j.origin;tick(40);check(b.pays==0&&Decode(b.o.marker)->stage==11);
    b.o.port=j.destination;b.o.location=200;tick(1);check(Decode(b.o.marker)->stage==12);
    tick(60);check(b.o.cargo[j.good]==j.units/2&&b.pays==0);
    // Reconstruct from save without requiring the user to reopen the app.
    ++epoch;e.Dispatch(LogisticsABI::Reset,epoch,0,t);tick(1);check(b.o.cargo[j.good]==j.units/2&&e.View().marker==b.o.marker);tick(60);check(b.o.cargo[j.good]==0&&b.pays==1&&b.o.shipCredits==j.reward&&b.o.playerCredits==100&&Decode(b.o.marker)->stage==24);
    tick(90);check(b.pays==1);++epoch;e.Dispatch(LogisticsABI::Reset,epoch,0,t);tick(120);check(b.pays==1);
    e.Dispatch(LogisticsABI::Archive,epoch,0,t);check(b.o.marker==0&&b.o.completed==1);int reads=b.captures;tick(60);check(b.captures==reads);
    // Fault stops auto transfers. Resume cannot rearm uncertain payment.
    auto second=Board(b.o).front();e.Dispatch(LogisticsABI::Accept,epoch,second.code,t);b.fail=true;tick(12);check(e.Fault()&&b.o.cargo[second.good]==0);int writes=b.writes;tick(100);check(b.writes==writes);b.fail=false;e.Dispatch(LogisticsABI::Resume,epoch,0,t);tick(12);check(!e.Fault()&&b.o.cargo[second.good]==second.units/10);
    auto origShip=b.o.ship;b.o.ship=99;tick(50);check(b.o.cargo[second.good]==second.units/10&&!e.View().ready);b.o.ship=origShip;
    e.Dispatch(LogisticsABI::Abort,epoch,0,t);check(b.o.marker==0&&b.o.cargo[second.good]==0&&b.pays==1);
    b.o.marker=Encode({second,23});++epoch;e.Dispatch(LogisticsABI::Reset,epoch,0,t);tick(100);e.Dispatch(LogisticsABI::Resume,epoch,0,t);tick(100);check(b.pays==1&&Decode(b.o.marker)->stage==23);
    // Epoch guard prevents even a probe while the save is being changed.
    b.current=false;reads=b.captures;tick(20);check(b.captures==reads&&b.pays==1);
    // DLL-owned page model: no host-compiled commodity or port tables.
    Fake pageFake;
    for(int port=0;port<PortCount;++port){
        pageFake.o.port=port;
        auto offers=Board(pageFake.o);
        auto blocks=MakeFreightPage("@cc:freight-board",pageFake.o,false,0,"");
        check(blocks.size()<=LogisticsABI::MaxBlocks&&!offers.empty());
        for(const auto& offer:offers){
            auto detail=MakeFreightPage("@cc:freight-detail:"+std::to_string(offer.code),pageFake.o,false,0,"");
            check(std::any_of(detail.begin(),detail.end(),[&](const auto& block){return block.target=="@cc:freight-accept:"+std::to_string(offer.code);}));
        }
        auto shipment=offers.front();
        for(int stage=1;stage<=24;++stage){
            pageFake.o.marker=Encode({shipment,stage});pageFake.o.cargo={0,0,0};pageFake.o.cargo[shipment.good]=Expected({shipment,stage});
            auto page=MakeFreightPage("@cc:freight-active",pageFake.o,false,120,"");
            check(page.size()<=LogisticsABI::MaxBlocks&&std::any_of(page.begin(),page.end(),[&](const auto& block){return block.kind==LogisticsABI::Graphic&&block.fill>=0&&block.fill<=1&&block.stage==stage;}));
        }
        pageFake.o.marker=0;pageFake.o.cargo={0,0,0};
    }
    std::cout<<"Captain Logistics engine: "<<checks<<" end-to-end simulated checks passed.\n";
}

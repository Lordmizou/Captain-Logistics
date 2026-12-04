#include "multi_layout.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace CaptainLogistics;
struct Fake {
    Fleet f;int captures=0,writes=0,pays=0;std::array<int,Slots> loads{},unloads{};bool safe=true,fail=false;
    Fake(){auto& o=f.common;o.ready=true;o.ship=42;o.location=100;o.landed=true;o.port=0;o.capacity=300;o.used=100;o.completed=0;o.shipCredits=0;o.playerCredits=10;f.marker.fill(0);}
    bool Current(std::uint64_t){return true;}bool Safe(std::uint64_t){return safe;}
    Fleet CaptureFleet(std::uint64_t){++captures;return f;}
    void Notify(const std::string&){}
    EngineResult ExecuteFleet(const Fleet& old,int slot,const Plan& plan,std::uint64_t){
        auto p=FleetPrepare(f,slot,plan.kind,plan.job);if(fail||!p||!SamePlan(*p,plan)||!SameFleet(old,f))return {false,"test fault"};
        ++writes;if(plan.kind==Kind::LoadBatch)++loads[slot];if(plan.kind==Kind::UnloadBatch)++unloads[slot];
        if(plan.delta){f.cargo[slot][plan.good]+=plan.delta;f.common.used+=plan.delta;}
        f.marker[slot]=plan.nextMarker;if(plan.kind==Kind::Pay){++pays;++f.marker[slot];++f.common.completed;f.common.shipCredits+=plan.reward;}
        return {true,"verified"};
    }
};
int main(){int checks=0;auto check=[&](bool v){++checks;if(!v){std::cerr<<"Multi check failed "<<checks<<"\n";std::abort();}};
    std::set<unsigned> ids{0x804};for(int i=0;i<Slots;++i){check(ids.insert(SlotManifestID(i)).second);for(int g=0;g<GoodsCount;++g)check(ids.insert(SlotCargoID(i,g)).second);}check(ids.size()==17);
    Fake b;FleetEngine<Fake> e(b);double now=1;std::uint64_t ep=1;
    auto cmd=[&](LogisticsABI::Op op,int value=0){e.Dispatch(op,ep,value,now);};auto tick=[&](int seconds){for(int i=0;i<seconds;++i){++now;cmd(LogisticsABI::Tick);}};
    cmd(LogisticsABI::Reset);tick(20);check(b.captures==1&&b.writes==0);cmd(LogisticsABI::Refresh);
    auto j0=*DecodeJob(OfferCode(0,1,1,0));auto j1=*DecodeJob(OfferCode(0,2,1,0));auto j2=*DecodeJob(OfferCode(0,3,0,0));auto j3=*DecodeJob(OfferCode(0,4,0,0));auto over=*DecodeJob(OfferCode(0,5,0,1));
    cmd(LogisticsABI::Accept,j0.code);check(b.f.Reserved()==80);cmd(LogisticsABI::Accept,j0.code);check(b.f.ActiveCount()==1);
    cmd(LogisticsABI::Accept,j1.code);check(b.f.Reserved()==160&&b.f.ActiveCount()==2);
    auto offers=FleetBoard(b.f);check(std::none_of(offers.begin(),offers.end(),[&](const Job& j){return j.code==j0.code||j.code==j1.code||j.units>40;}));
    cmd(LogisticsABI::Accept,j2.code);check(b.f.Reserved()==180);cmd(LogisticsABI::Accept,over.code);check(b.f.ActiveCount()==3);
    cmd(LogisticsABI::Accept,j3.code);check(b.f.ActiveCount()==4&&b.f.Reserved()==200&&FleetBoard(b.f).empty());
    check(!b.f.DepartureReady());tick(1);check(b.loads[0]==1&&b.loads[1]==0&&b.f.Reserved()==174&&b.f.common.used==126); // 26 first batch -> reserved 174
    tick(89);check(b.loads[0]==1);tick(1);check(b.loads[0]==2&&b.loads[1]==0);
    b.safe=false;tick(100);check(b.loads[0]==2);b.safe=true;tick(1);check(b.loads[0]==3);tick(1);check(b.loads[1]==1);
    ++ep;cmd(LogisticsABI::Reset);tick(500);check(b.f.DepartureReady()&&b.f.Reserved()==0&&b.f.common.used==300);for(int i=0;i<Slots;++i)check(b.loads[i]==3);
    auto page=MakeFleetPage("@cc:freight-active",e.View(),e.Fault(),[&](int i){return e.Remaining(i);},"");check(std::count_if(page.begin(),page.end(),[](auto& x){return x.kind==LogisticsABI::Link;})==6);
    for(int i=0;i<Slots;++i){auto detail=MakeFleetPage(ActiveSlotPage(i),e.View(),false,[](int){return 0;},"");const auto link="@cc:freight-autopilot:"+std::to_string(b.f.marker[i]);check(std::any_of(detail.begin(),detail.end(),[&](auto& x){return x.target==link;}));}
    // Wrong port does not remove anything. Each delivery gets its own payment.
    b.f.common.landed=false;b.f.common.port=-1;tick(20);check(b.pays==0&&b.f.Freight()==200);
    b.f.common.landed=true;b.f.common.port=1;b.f.common.location=101;tick(200);check(b.pays==1&&b.f.cargo[0][j0.good]==0&&b.f.cargo[1][j1.good]==80&&b.f.common.shipCredits==j0.reward);
    int receipt=b.f.marker[0];++ep;cmd(LogisticsABI::Reset);tick(200);check(b.pays==1);cmd(LogisticsABI::Archive,receipt);check(!b.f.marker[0]);
    cmd(LogisticsABI::Archive,receipt);check(!b.f.marker[0]&&b.f.ActiveCount()==3);
    b.f.common.port=2;b.f.common.location=102;tick(200);check(b.pays==2&&b.f.common.shipCredits==j0.reward+j1.reward);
    b.f.common.port=3;b.f.common.location=103;tick(130);check(b.pays==3);
    b.f.common.port=4;b.f.common.location=104;tick(130);check(b.pays==4&&b.f.Freight()==0&&b.f.common.used==100);
    for(int i=0;i<Slots;++i)check(b.unloads[i]==3);check(b.f.common.completed==4);
    int reads=b.captures;tick(60);check(b.captures==reads);
    // Simulate an interrupted payment arm: never pay again after reload.
    b.f.marker[0]=Encode({j0,23});b.f.common.port=1;++ep;cmd(LogisticsABI::Reset);tick(200);check(b.pays==4&&!b.f.DepartureReady());
    cmd(LogisticsABI::Resume,b.f.marker[0]);tick(30);check(b.pays==4);
    // Cross-slot corruption blocks all payments/transfers, not just its own.
    b.f.marker[0]=0;b.f.marker[1]=0;b.f.marker[2]=0;b.f.marker[3]=0;b.f.cargo[2][0]=1;++ep;cmd(LogisticsABI::Reset);tick(3);check(!e.View().Consistent()&&FleetBoard(e.View()).empty());
    // Existing legacy slot zero remains valid and receives no ID migration.
    Fake legacy;auto old=*DecodeJob(Code(0,1,0));legacy.f.marker[0]=Encode({old,11});legacy.f.cargo[0][0]=old.units;legacy.f.common.used+=old.units;check(legacy.f.Consistent()&&legacy.f.DepartureReady());
    // Destination ordering and aggregate capacity across varied combinations.
    for(int port=0;port<PortCount;++port)for(int cap=0;cap<1000;cap+=10){Fake t;t.f.common.port=port;t.f.common.capacity=cap;t.f.common.used=0;auto js=FleetBoard(t.f);for(auto& j:js){check(j.units<=cap&&j.origin==port&&j.destination!=port);check(FleetPrepare(t.f,0,Kind::Accept,j.code).has_value());}}
    std::cout<<checks<<" multi-shipment and reservation checks passed\n";
}

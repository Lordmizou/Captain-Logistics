#pragma once
// Captain Logistics 0.2: pure freight state machine. No game types, threads or I/O.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
namespace CaptainLogistics {
inline constexpr int LegacyBatches=10, LegacyBatchSeconds=12, Stages=32, Tiers=3;
struct Port { const char* name; const char* system; const char* body; const char* alias; };
inline constexpr std::array Ports{
    Port{"New Atlantis","Alpha Centauri","Jemison","New Atlantis Spaceport"},
    Port{"Gagarin Landing","Alpha Centauri","Gagarin","Gagarin"},
    Port{"Cydonia","Sol","Mars","Cydonia Spaceport"},
    Port{"New Homestead","Sol","Titan","New Homestead Spaceport"},
    Port{"Akila City","Cheyenne","Akila","Akila City Spaceport"},
    Port{"Neon","Volii","Volii Alpha","Neon Spaceport"},
    Port{"HopeTown","Valo","Polvo","Hopetown"},
    Port{"Paradiso","Porrima","Porrima II","Paradiso Spaceport"}
};
// Names are exact, English base-game names. Native adapter must supply actual
// landed ship location and planet, never a starmap selection or player interior.
inline int MatchPort(std::string_view name,std::string_view body) {
    for (int i=0;i<int(Ports.size());++i)
        if ((name==Ports[i].name || name==Ports[i].alias) && body==Ports[i].body) return i;
    return -1;
}
struct Commodity { const char* name; const char* client; int units; int localPay; };
inline constexpr std::array Goods{
    Commodity{"Medical supplies","Reliant Medical",20,1200},
    Commodity{"Broadcast nodes","UC Distribution",80,3400},
    Commodity{"Industrial components","Trade Authority",200,7600}
};
inline constexpr int PortCount=int(Ports.size()), GoodsCount=int(Goods.size());
inline constexpr int LegacyCodes=PortCount*PortCount*GoodsCount;
inline constexpr int MaxCode=LegacyCodes*(Tiers+1);
inline constexpr std::array<const char*,Tiers> TierNames{"LIGHT","STANDARD","BULK"};
inline constexpr std::array<int,Tiers> TierMultipliers{1,2,4};
struct Job { int code=0, origin=-1, destination=-1, good=-1, units=0, reward=0; bool local=false; int tier=-1; };
inline bool Legacy(const Job& j){return j.tier<0;}
inline int Duration(const Job& j){
    if(Legacy(j))return 120;
    return j.units<=20?120:j.units<=40?150:j.units<=80?180:j.units<=160?240:j.units<=200?300:j.units<=320?360:j.units<=400?420:600;
}
inline const char* TierName(const Job& j){return Legacy(j)?"ORIGINAL":TierNames[j.tier];}
// All pre-0.2 codes and manifest counts are preserved. New offers use
// a disjoint code range; existing 10-step shipments retain their old schedule.
inline std::optional<Job> DecodeJob(int code) {
    if(code<1||code>MaxCode)return {};
    const bool old=code<=LegacyCodes;
    int n=old?code-1:code-1-LegacyCodes;
    const int tier=old?-1:n%Tiers;
    if(!old)n/=Tiers;
    const int good=n%GoodsCount, dest=(n/GoodsCount)%PortCount, orig=n/(GoodsCount*PortCount);
    if(orig==dest)return {};
    const bool local=std::string_view(Ports[orig].system)==Ports[dest].system;
    const int multiplier=old?1:TierMultipliers[tier];
    const int pay=Goods[good].localPay*multiplier;
    return Job{code,orig,dest,good,Goods[good].units*multiplier,local?pay:pay*3/2,local,tier};
}
inline int Code(int origin,int dest,int good){return 1+(origin*PortCount+dest)*GoodsCount+good;}
inline int OfferCode(int origin,int dest,int good,int tier){return LegacyCodes+1+((origin*PortCount+dest)*GoodsCount+good)*Tiers+tier;}
inline bool TradeLane(int a,int b){return (a==3&&b==0)||(a==0&&b==3)||(a==2&&b==3)||(a==3&&b==2);}
// One active, save-native manifest; no changes to inventory forms or ABI.
// Original stages: 1..10 load, 11 aboard, 12..21 unload, 22 unloaded,
// 23 payment armed, 24 paid. New codes use 1,2,3 and 12,13,14 only.
struct State { Job job; int stage=0; };
inline int Encode(const State& s){return s.job.code*Stages+s.stage;}
inline bool ValidStage(const Job& j,int st){return st>=1&&st<=24&&(Legacy(j)||st<=3||st==11||(st>=12&&st<=14)||st>=22);}
inline std::optional<State> Decode(int marker) {
    if(marker<=0)return {};
    auto job=DecodeJob(marker/Stages);const int stage=marker%Stages;
    if(!job || !ValidStage(*job,stage))return {};
    return State{*job,stage};
}
inline int BatchCount(const Job& j){return Legacy(j)?LegacyBatches:3;}
inline int DoneBatches(const State& s) {
    if(s.stage<=10)return s.stage-1;
    if(s.stage==11)return BatchCount(s.job);
    if(s.stage<=21)return s.stage-12;
    return BatchCount(s.job);
}
inline int Expected(const State& s) {
    const int loaded=s.job.units*DoneBatches(s)/BatchCount(s.job);
    if(s.stage<=10)return loaded;
    if(s.stage==11)return s.job.units;
    if(s.stage<=21)return s.job.units-loaded;
    return 0;
}
inline int NextStage(const State& s){
    if(!Legacy(s.job)&&s.stage==3)return 11;
    if(!Legacy(s.job)&&s.stage==14)return 22;
    return s.stage+1;
}
inline int WaitSeconds(const State& s){
    if(s.stage==11||s.stage>=22)return 0;
    if(Legacy(s.job))return LegacyBatchSeconds;
    // Begin now, middle at half duration, end at full duration.
    return DoneBatches(s)==0?0:Duration(s.job)/2;
}
struct Observation {
    bool ready=false, landed=false, docked=false;
    std::uint32_t ship=0, location=0;
    int port=-1, marker=-1, completed=-1, shipCredits=-1, playerCredits=-1;
    std::array<int,GoodsCount> cargo{-1,-1,-1};
    double capacity=0, used=0, reserved=0;
    std::string shipName, place, body, status;
    std::vector<int> blockedCodes;
};
inline bool Valid(const Observation& o) {
    return o.ready && o.ship && o.marker>=0 && o.completed>=0 && o.shipCredits>=0 && o.playerCredits>=0 &&
        std::isfinite(o.capacity) && std::isfinite(o.used) && o.capacity>=0 && o.used>=0 && std::isfinite(o.reserved) && o.reserved>=0 &&
        std::all_of(o.cargo.begin(),o.cargo.end(),[](int n){return n>=0;});
}
inline bool Service(const Observation& o) {return Valid(o)&&o.landed&&!o.docked&&o.location&&o.port>=0&&o.port<PortCount;}
inline bool ManifestMatches(const Observation& o) {
    if(!Valid(o))return false;
    auto s=Decode(o.marker);
    if(o.marker && !s)return false;
    for(int i=0;i<GoodsCount;++i)if(o.cargo[i]!=(s&&s->job.good==i?Expected(*s):0))return false;
    return true;
}
// Repeatable spot freight: every supported destination has three commodity
// types and three sizes, filtered against actual free hold capacity. Local
// routes first; established trade lanes next. No random reset or expiry.
inline std::vector<Job> Board(const Observation& o) {
    std::vector<Job> offers;
    if(!Service(o)||o.marker||!ManifestMatches(o))return offers;
    for(int d=0;d<PortCount;++d)for(int tier=0;tier<Tiers;++tier)for(int g=0;g<GoodsCount;++g){
        auto j=DecodeJob(OfferCode(o.port,d,g,tier));
        if(!j||j->units>o.capacity-o.used-o.reserved+0.001||std::find(o.blockedCodes.begin(),o.blockedCodes.end(),j->code)!=o.blockedCodes.end())continue;
        offers.push_back(*j);
    }
    std::stable_sort(offers.begin(),offers.end(),[](const Job& a,const Job& b){
        if(a.local!=b.local)return a.local>b.local;
        const bool at=TradeLane(a.origin,a.destination),bt=TradeLane(b.origin,b.destination);
        if(at!=bt)return at>bt;
        return a.destination<b.destination;
    });
    return offers;
}
enum class Kind { None, Accept, LoadBatch, BeginUnload, UnloadBatch, Pay, Archive, Abort };
struct Plan { Kind kind=Kind::None; int marker=0, nextMarker=0, job=0, good=-1, delta=0, reward=0; };
inline bool SamePlan(const Plan& a,const Plan& b){return a.kind==b.kind&&a.marker==b.marker&&a.nextMarker==b.nextMarker&&a.job==b.job&&a.good==b.good&&a.delta==b.delta&&a.reward==b.reward;}
inline std::optional<Plan> Prepare(const Observation& o,Kind kind,int job=0) {
    if(!Valid(o)||!ManifestMatches(o))return {};
    auto s=Decode(o.marker);
    if(kind==Kind::Accept){
        if(!Service(o)||o.marker)return {};
        auto offers=Board(o);auto it=std::find_if(offers.begin(),offers.end(),[&](const Job& j){return j.code==job;});
        if(it==offers.end())return {};
        return Plan{kind,0,Encode({*it,1}),it->code,it->good,0,0};
    }
    if(!s)return {};
    const int m=o.marker, stage=s->stage;
    const bool origin=Service(o)&&o.port==s->job.origin, dest=Service(o)&&o.port==s->job.destination;
    Plan p{kind,m,Encode({s->job,NextStage(*s)}),s->job.code,s->job.good,0,0};
    switch(kind){
        case Kind::LoadBatch: if(!origin||stage>10)return {};p.delta=Expected({s->job,NextStage(*s)})-Expected(*s);if(p.delta<=0||o.capacity-o.used-o.reserved+0.001<p.delta)return {};break;
        case Kind::BeginUnload: if(!dest||stage!=11)return {};break;
        case Kind::UnloadBatch: if(!dest||stage<12||stage>21)return {};p.delta=Expected({s->job,NextStage(*s)})-Expected(*s);if(p.delta>=0)return {};break;
        case Kind::Pay: if(!dest||stage!=22||o.shipCredits>std::numeric_limits<int>::max()-s->job.reward||o.completed==std::numeric_limits<int>::max())return {};p.reward=s->job.reward;break;
        case Kind::Archive: if(stage!=24)return {};p.nextMarker=0;break;
        case Kind::Abort: if(!Service(o)||stage>=22)return {};p.delta=-Expected(*s);p.nextMarker=0;break;
        default:return {};
    }
    return p;
}
inline Kind Automatic(const Observation& o) {
    auto s=Decode(o.marker);if(!s)return Kind::None;
    const auto k=s->stage<=10?Kind::LoadBatch:s->stage==11?Kind::BeginUnload:s->stage<=21?Kind::UnloadBatch:s->stage==22?Kind::Pay:Kind::None;
    return Prepare(o,k)?k:Kind::None;
}
inline bool Timed(Kind k){return k==Kind::LoadBatch||k==Kind::UnloadBatch;}
// The engine can credit a real-time gap only after revalidating the same
// parked ship and service location. Legacy callers keep the old cadence.
// A long gap never directly emits writes; one due batch per dispatch maximum.
struct Timer {
    int marker=-1;std::uint32_t ship=0;double elapsed=0;
    void Reset(){marker=-1;ship=0;elapsed=0;}
    bool Advance(const Observation& o,Kind k,double dt,bool sameServiceGap=false){
        if(marker!=o.marker||ship!=o.ship){marker=o.marker;ship=o.ship;elapsed=0;}
        if(!Timed(k))return false;
        auto s=Decode(o.marker);if(!s)return false;
        const int wait=WaitSeconds(*s);
        const bool catchUp=sameServiceGap&&!Legacy(s->job);
        if(std::isfinite(dt)&&dt>0&&(dt<=2.5||catchUp))
            elapsed=std::min<double>(wait+(catchUp?Duration(s->job):0),elapsed+dt);
        return elapsed>=wait;
    }
    void Pause(){elapsed=0;}
    int Remaining(const State& s)const{
        if(s.stage==11||s.stage>=22)return 0;
        const int done=DoneBatches(s);
        const int remaining=Legacy(s.job)?(LegacyBatches-done)*LegacyBatchSeconds:(done==0?Duration(s.job):(3-done)*Duration(s.job)/2);
        return std::max(0,int(std::ceil(remaining-(marker==Encode(s)?elapsed:0))));
    }
};
}

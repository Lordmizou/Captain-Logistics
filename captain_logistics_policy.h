#pragma once
// Captain Logistics 0.1: pure freight state machine. No game types, threads or I/O.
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
inline constexpr int Batches=10, BatchSeconds=12, Stages=32;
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
struct Job { int code=0, origin=-1, destination=-1, good=-1, units=0, reward=0; bool local=false; };
inline std::optional<Job> DecodeJob(int code) {
    if (code<1 || code>PortCount*PortCount*GoodsCount) return {};
    const int n=code-1, good=n%GoodsCount, dest=(n/GoodsCount)%PortCount, orig=n/(GoodsCount*PortCount);
    if (orig==dest) return {};
    const bool local=std::string_view(Ports[orig].system)==Ports[dest].system;
    return Job{code,orig,dest,good,Goods[good].units,local?Goods[good].localPay:Goods[good].localPay*3/2,local};
}
inline int Code(int origin,int dest,int good){return 1+(origin*PortCount+dest)*GoodsCount+good;}
// All freight units weigh 1 kg; exactly divisible into ten batches.
// A positive, zero-mass manifest stack in player inventory encodes job + phase.
// It is save-native, not an external sidecar. Do not edit the manifest in inventory.
// Stage 1..10 = loading, 11 = aboard, 12..21 = unloading,
// 22 = unloaded, 23 = payment armed/needs review, 24 = verified paid.
struct State { Job job; int stage=0; };
inline int Encode(const State& s){return s.job.code*Stages+s.stage;}
inline std::optional<State> Decode(int marker) {
    if(marker<=0)return {};
    auto job=DecodeJob(marker/Stages);const int stage=marker%Stages;
    if(!job || stage<1 || stage>24)return {};
    return State{*job,stage};
}
inline int Expected(const State& s) {
    if(s.stage<=10)return (s.stage-1)*s.job.units/Batches;
    if(s.stage==11)return s.job.units;
    if(s.stage<=21)return (22-s.stage)*s.job.units/Batches;
    return 0;
}
inline int DoneBatches(const State& s) {
    if(s.stage<=10)return s.stage-1;
    if(s.stage==11)return 10;
    if(s.stage<=21)return s.stage-12;
    return 10;
}
struct Observation {
    bool ready=false, landed=false, docked=false;
    std::uint32_t ship=0, location=0;
    int port=-1, marker=-1, completed=-1, shipCredits=-1, playerCredits=-1;
    std::array<int,GoodsCount> cargo{-1,-1,-1};
    double capacity=0, used=0;
    std::string shipName, place, body, status;
};
inline bool Valid(const Observation& o) {
    return o.ready && o.ship && o.marker>=0 && o.completed>=0 && o.shipCredits>=0 && o.playerCredits>=0 &&
        std::isfinite(o.capacity) && std::isfinite(o.used) && o.capacity>=0 && o.used>=0 &&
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
// 3 local offers per same-system destination, one long-distance offer.
// Ports without a local destination do not fabricate one. Rotate the remote
// destination after each recorded delivery; capacity filtering is explicit.
inline std::vector<Job> Board(const Observation& o) {
    std::vector<Job> local,remote;
    if(!Service(o)||o.marker||!ManifestMatches(o))return local;
    for(int d=0;d<PortCount;++d)for(int g=0;g<GoodsCount;++g){
        auto j=DecodeJob(Code(o.port,d,g));
        if(!j||j->units>o.capacity-o.used+0.001)continue;
        (j->local?local:remote).push_back(*j);
    }
    if(!remote.empty()){
        const auto start=std::size_t(o.completed)%remote.size();
        if(local.empty())for(std::size_t i=0;i<std::min<std::size_t>(4,remote.size());++i)local.push_back(remote[(start+i)%remote.size()]);
        else local.push_back(remote[start]);
    }
    return local;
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
    const int m=o.marker, stage=s->stage, q=s->job.units/Batches;
    const bool origin=Service(o)&&o.port==s->job.origin, dest=Service(o)&&o.port==s->job.destination;
    Plan p{kind,m,m+1,s->job.code,s->job.good,0,0};
    switch(kind){
        case Kind::LoadBatch: if(!origin||stage>10||o.capacity-o.used+0.001<q)return {};p.delta=q;break;
        case Kind::BeginUnload: if(!dest||stage!=11)return {};break;
        case Kind::UnloadBatch: if(!dest||stage<12||stage>21)return {};p.delta=-q;break;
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
// Feed elapsed real seconds only while observation is valid. Large gaps (pause,
// freeze, loading) never cause a burst of inventory writes. Restart unfinished
// 12-second batch after reload; already committed steps remain in the save.
struct Timer {
    int marker=-1;std::uint32_t ship=0;double elapsed=0;
    void Reset(){marker=-1;ship=0;elapsed=0;}
    bool Advance(const Observation& o,Kind k,double dt){
        if(marker!=o.marker||ship!=o.ship){marker=o.marker;ship=o.ship;elapsed=0;}
        if(!Timed(k))return false;
        if(std::isfinite(dt)&&dt>0&&dt<=2.5)elapsed=std::min<double>(BatchSeconds,elapsed+dt);
        return elapsed>=BatchSeconds;
    }
    void Pause(){elapsed=0;}
    int Remaining(const State& s)const{
        if(s.stage==11||s.stage>=22)return 0;
        return std::max(0,int(std::ceil((Batches-DoneBatches(s))*BatchSeconds-(marker==Encode(s)?elapsed:0))));
    }
};
}

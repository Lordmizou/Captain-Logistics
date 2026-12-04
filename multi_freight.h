#pragma once
#include "logistics_engine.h"
#include <array>
namespace CaptainLogistics {
// Four independent save-native manifests. Slot 0 preserves all legacy IDs.
inline constexpr int Slots=4;
constexpr std::uint32_t SlotCargoID(int slot,int good){return slot==0?0x800+good:0x805+(slot-1)*4+good;}
constexpr std::uint32_t SlotManifestID(int slot){return slot==0?0x803:SlotCargoID(slot,0)+3;}
struct Fleet {
    Observation common;
    std::array<int,Slots> marker{-1,-1,-1,-1};
    std::array<std::array<int,GoodsCount>,Slots> cargo{};
    int ActiveCount()const {int n=0;for(int m:marker)if(m>0)++n;return n;}
    int FreeSlot()const {for(int i=0;i<Slots;++i)if(marker[i]==0)return i;return -1;}
    int Freight()const {int n=0;for(auto& a:cargo)for(int v:a)if(v>0&&v<=800)n+=v;return n;}
    int Reserved(int except=-1)const {int n=0;for(int i=0;i<Slots;++i)if(i!=except){auto s=Decode(marker[i]);if(s&&s->stage<=10)n+=s->job.units-Expected(*s);}return n;}
    Observation Slot(int i)const {
        auto o=common;o.marker=marker[i];o.cargo=cargo[i];o.reserved=Reserved(i);for(int j=0;j<Slots;++j)if(j!=i){auto s=Decode(marker[j]);if(s)o.blockedCodes.push_back(s->job.code);}return o;
    }
    bool Consistent()const {
        if(!common.ready)return false;
        for(int i=0;i<Slots;++i){
            if(!ManifestMatches(Slot(i)))return false;
            const auto s=Decode(marker[i]);
            if(s)for(int j=0;j<i;++j){auto a=Decode(marker[j]);if(a&&a->job.code==s->job.code)return false;}
        }
        return true;
    }
    bool HasCode(int code)const{for(int m:marker){auto s=Decode(m);if(s&&s->job.code==code)return true;}return false;}
    bool DepartureReady()const {
        if(!Consistent()||common.docked)return false;
        bool loaded=false;
        for(int m:marker){auto s=Decode(m);if(!s)continue;if(s->stage==11)loaded=true;else if(s->stage!=24)return false;}
        return loaded;
    }
    int ServiceSlot()const {
        if(!Consistent())return -1;
        // Finish a running service (including payment) before beginning another.
        for(int i=0;i<Slots;++i){const auto s=Decode(marker[i]);if(s&&(s->stage==22||(s->stage>=12&&s->stage<=21)||(s->stage>1&&s->stage<=10))&&Automatic(Slot(i))!=Kind::None)return i;}
        for(int i=0;i<Slots;++i)if(Automatic(Slot(i))!=Kind::None)return i;
        return -1;
    }
    int DisplaySlot()const{int i=ServiceSlot();if(i>=0)return i;for(i=0;i<Slots;++i)if(marker[i]>0)return i;return 0;}
};
inline std::vector<Job> FleetBoard(const Fleet& f){
    const int slot=f.FreeSlot();if(slot<0||!f.Consistent())return {};
    auto jobs=Board(f.Slot(slot));jobs.erase(std::remove_if(jobs.begin(),jobs.end(),[&](const Job& j){return f.HasCode(j.code);}),jobs.end());return jobs;
}
inline std::optional<Plan> FleetPrepare(const Fleet& f,int slot,Kind k,int job=0){
    if(slot<0||slot>=Slots||!f.Consistent())return {};
    if(k==Kind::Accept&&f.HasCode(job))return {};
    return Prepare(f.Slot(slot),k,job);
}
inline bool SameFleet(const Fleet& a,const Fleet& b){
    return a.common.ready&&b.common.ready&&a.common.ship==b.common.ship&&a.common.location==b.common.location&&a.common.port==b.common.port&&a.marker==b.marker&&a.cargo==b.cargo&&a.common.completed==b.common.completed;
}
template<class Backend> class FleetEngine {
    Backend& backend;
    std::uint64_t epoch_=0;std::uint32_t owner_=0;
    bool known_=false,fault_=false;double next_=0,lastRead_=-1e30,last_=0,carry_=0;
    int clockSlot_=-1,clockJob_=0;Kind clockKind_=Kind::None;
    std::uint32_t clockShip_=0,clockLocation_=0;
    Timer timer_;Fleet view_;std::string message_;
    void ClearClock(){timer_.Reset();clockSlot_=-1;clockJob_=0;clockKind_=Kind::None;clockShip_=clockLocation_=0;last_=carry_=0;}
    bool SameClock(int slot,const State& s,Kind k)const{return clockSlot_==slot&&clockJob_==s.job.code&&clockKind_==k&&clockShip_==view_.common.ship&&clockLocation_==view_.common.location;}
    void Refresh(double now,bool force=false){
        if(!backend.Safe(epoch_)||(!force&&now-lastRead_<1))return;
        lastRead_=now;auto f=backend.CaptureFleet(epoch_);if(!backend.Current(epoch_))return;
        if(!f.common.ready){view_.common.ready=false;view_.common.port=-1;view_.common.status=std::move(f.common.status);return;}
        if(owner_&&f.common.ship!=owner_&&view_.ActiveCount()){
            ClearClock();view_.common.ready=false;view_.common.port=-1;view_.common.status="Return to the original freight ship.";return;
        }
        known_=true;if(f.ActiveCount()){if(!owner_)owner_=f.common.ship;}else owner_=0;
        view_=std::move(f);
    }
    bool Execute(int slot,Kind k,int job,double now){
        if(fault_||!backend.Safe(epoch_))return false;
        auto plan=FleetPrepare(view_,slot,k,job);
        if(!plan){message_="Operation unavailable. Verify capacity, port and manifests.";return false;}
        auto r=backend.ExecuteFleet(view_,slot,*plan,epoch_);if(!backend.Current(epoch_))return false;
        if(!r.ok){fault_=true;message_=r.message.empty()?"Transfer could not be verified.":r.message;ClearClock();}
        else if(k!=Kind::LoadBatch&&k!=Kind::UnloadBatch)message_=r.message;
        if(k!=Kind::Accept&&clockSlot_==slot){timer_.Reset();last_=now;if(k==Kind::Abort||k==Kind::Archive||k==Kind::Pay)ClearClock();}
        Refresh(now,true);
        if(r.ok&&k==Kind::LoadBatch){auto s=Decode(view_.marker[slot]);if(s&&s->stage==11)backend.Notify("Shipment loaded. "+std::to_string(view_.Reserved())+" kg still reserved for other jobs.");}
        if(r.ok&&(k==Kind::Pay||k==Kind::Abort))backend.Notify(r.message);
        return r.ok;
    }
public:
    explicit FleetEngine(Backend& b):backend(b){}
    const Fleet& View()const{return view_;} bool Fault()const{return fault_;}const std::string& Message()const{return message_;}
    int Remaining(int slot)const{if(slot<0||slot>=Slots)return 0;auto s=Decode(view_.marker[slot]);if(!s)return 0;return slot==clockSlot_?std::max(0,timer_.Remaining(*s)-int(carry_)):Timer{}.Remaining(*s);}
    void Reset(std::uint64_t e){epoch_=e;owner_=0;known_=fault_=false;next_=0;lastRead_=-1e30;ClearClock();view_={};message_.clear();}
    void Dispatch(LogisticsABI::Op op,std::uint64_t epoch,int job,double now){
        if(op==LogisticsABI::Reset||epoch!=epoch_){Reset(epoch);if(op==LogisticsABI::Reset)return;}
        if(!backend.Current(epoch_))return;
        if(op==LogisticsABI::Tick){
            if(fault_||now<next_)return;
            if(known_&&std::none_of(view_.marker.begin(),view_.marker.end(),[](int m){auto s=Decode(m);return s&&s->stage<23;}))return;
            next_=now+1;
            if(!backend.Safe(epoch_))return;
            Refresh(now);
            if(!view_.common.ready){next_=now+2;return;}
            if(!view_.Consistent()){ClearClock();next_=now+5;return;}
            const int slot=view_.ServiceSlot();if(slot<0){ClearClock();next_=now+5;return;}
            auto s=Decode(view_.marker[slot]);if(!s){ClearClock();return;}
            const auto o=view_.Slot(slot);const auto kind=Automatic(o);
            double surplus=0;
            if(Timed(kind)){
                const bool same=SameClock(slot,*s,kind);if(!same)ClearClock();
                const double dt=same&&last_>0&&now>=last_?now-last_+carry_:0;
                clockSlot_=slot;clockJob_=s->job.code;clockKind_=kind;clockShip_=o.ship;clockLocation_=o.location;last_=now;carry_=0;
                if(!timer_.Advance(o,kind,dt,same))return;
                surplus=Legacy(s->job)?0:std::max(0.0,timer_.elapsed-WaitSeconds(*s));
            }else ClearClock();
            if(Execute(slot,kind,0,now)&&Timed(kind)){
                auto after=Decode(view_.marker[slot]);
                if(after&&SameClock(slot,*after,kind)&&Automatic(view_.Slot(slot))==kind)carry_=surplus;else ClearClock();
            }
            // Pay on the next verified tick, not in the same frame as the final removal.
            return;
        }
        if(!backend.Safe(epoch_)){view_.common.ready=false;view_.common.port=-1;view_.common.status="Freight paused while game is busy.";return;}
        Refresh(now,op!=LogisticsABI::Refresh);
        if(op==LogisticsABI::Refresh)return;
        if(op==LogisticsABI::Accept){int slot=view_.FreeSlot();if(slot<0){message_="All four contract slots are occupied.";return;}Execute(slot,Kind::Accept,job,now);next_=std::min(next_,now+1);return;}
        // Exact manifest identity on destructive UI actions; legacy action 0
        // is accepted only for slot zero. A changed stage requires fresh confirmation.
        int slot=job==0?0:-1;
        if(job>0)for(int i=0;i<Slots;++i)if(view_.marker[i]==job)slot=i;
        if(slot<0||slot>=Slots){message_="Shipment changed; reopen its status.";return;}
        if(op==LogisticsABI::Archive)Execute(slot,Kind::Archive,0,now);
        if(op==LogisticsABI::Abort)Execute(slot,Kind::Abort,0,now);
        if(op==LogisticsABI::Resume){auto s=Decode(view_.marker[slot]);if(s&&s->stage==23){message_="Payment armed; manual review required, no automatic retry.";return;}if(!view_.Consistent()){message_="Restore all contract freight before resuming.";return;}fault_=false;message_="Freight verified; operations resumed.";ClearClock();next_=now;}
    }
};
}

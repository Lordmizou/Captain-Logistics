#pragma once
#include "logistics_abi.h"
#include "captain_logistics_policy.h"
#include <utility>
namespace CaptainLogistics {
// Single game-task owner. The host supplies observations/mutations; no render
// callbacks, worker threads, or native references survive a call. Time is
// monotonic real seconds supplied by caller, not UT or wall clock.
struct EngineResult { bool ok=false; std::string message; };
template<class Backend> class Engine {
    Backend& backend;
    std::uint64_t epoch_=0;
    bool known_=false;
    std::uint32_t owner_=0;
    double next_=0,last_=0,lastRead_=-1e30;
    Timer timer_;
    bool fault_=false;
    std::string message_;
    Observation view_;
    void Refresh(double now,bool force=false) {
        if(!backend.Safe(epoch_))return;
        if(!force && now-lastRead_<1.0)return;
        lastRead_=now;
        auto fresh=backend.Capture(epoch_);
        if(!backend.Current(epoch_))return;
        if(fresh.ready){
            // Never authorize cargo mutation in another ship within the same
            // loaded game. Persistent manifest count validates freight on reload.
            if(owner_ && fresh.marker>0 && fresh.ship!=owner_){
                view_.ready=false;view_.port=-1;view_.status="Return to the ship which accepted this contract.";
                return;
            }
            known_=true;
            if(fresh.marker>0&&!owner_)owner_=fresh.ship;
            if(fresh.marker==0)owner_=0;
            view_=std::move(fresh);
        }else{
            view_.ready=false;view_.port=-1;view_.status=std::move(fresh.status);
        }
    }
    bool Execute(Kind kind,int job,double now) {
        if(fault_||!backend.Safe(epoch_))return false;
        auto plan=Prepare(view_,kind,job);
        if(!plan){message_="Operation unavailable. Verify port, ship, manifest and cargo space.";return false;}
        auto result=backend.Execute(view_,*plan,epoch_);
        if(!backend.Current(epoch_))return false;
        if(!result.ok){fault_=true;message_=result.message.empty()?"Transfer could not be verified; review manifest.":result.message;}
        else if(kind!=Kind::LoadBatch&&kind!=Kind::UnloadBatch)message_=result.message;
        if(result.ok&&kind==Kind::Accept)owner_=view_.ship;
        timer_.Reset();last_=now;
        Refresh(now,true);
        if(result.ok&&(kind==Kind::Pay||kind==Kind::Abort))backend.Notify(result.message);
        if(result.ok&&kind==Kind::LoadBatch){const auto s=Decode(view_.marker);if(s&&s->stage==11)backend.Notify("Freight loaded. Departure clearance granted.");}
        return result.ok;
    }
public:
    explicit Engine(Backend& b):backend(b){}
    void Reset(std::uint64_t epoch){epoch_=epoch;known_=false;owner_=0;next_=last_=0;lastRead_=-1e30;timer_.Reset();fault_=false;message_.clear();view_={};}
    const Observation& View()const{return view_;}
    bool Fault()const{return fault_;}
    const std::string& Message()const{return message_;}
    int Remaining()const{auto s=Decode(view_.marker);return s?timer_.Remaining(*s):0;}
    void Dispatch(LogisticsABI::Op op,std::uint64_t epoch,int job,double now){
        if(op==LogisticsABI::Reset||epoch!=epoch_){Reset(epoch);if(op==LogisticsABI::Reset)return;}
        if(!backend.Current(epoch_))return;
        if(op==LogisticsABI::Tick){
            // Probe the save once to discover persisted active jobs. Once known
            // idle, do no native inventory work until the app is opened.
            if(known_&&(view_.marker<=0||fault_))return;
            if(now<next_)return;
            next_=now+1.0;
            if(!backend.Safe(epoch_)){timer_.Pause();last_=now;return;}
            if(!known_){int m=backend.Probe(epoch_);if(m<0){next_=now+5;return;}known_=true;view_.marker=m;last_=now;if(!m)return;}
            auto s=Decode(view_.marker);if(!s||s->stage>=23)return;
            const double dt=last_>0?now-last_:0;last_=now;
            Refresh(now);
            auto kind=Automatic(view_);
            if(kind==Kind::None){timer_.Pause();if(s->stage==11)next_=now+5.0;return;}
            if(Timed(kind)&&!timer_.Advance(view_,kind,dt))return;
            if(Execute(kind,0,now)&&kind==Kind::UnloadBatch&&Automatic(view_)==Kind::Pay)Execute(Kind::Pay,0,now);
            return;
        }
        if(!backend.Safe(epoch_)){view_.ready=false;view_.port=-1;view_.status="Freight paused while the game is busy.";return;}
        Refresh(now,op!=LogisticsABI::Refresh);
        switch(op){
            case LogisticsABI::Refresh:break;
            case LogisticsABI::Accept:Execute(Kind::Accept,job,now);break;
            case LogisticsABI::Archive:Execute(Kind::Archive,0,now);break;
            case LogisticsABI::Abort:Execute(Kind::Abort,0,now);break;
            case LogisticsABI::Resume:{
                if(!ManifestMatches(view_)){message_="Manifest is not reconciled. Restore contract freight to the ship.";break;}
                auto s=Decode(view_.marker);
                if(s&&s->stage==23){message_="Payment was armed and needs review. No automatic retry.";break;}
                fault_=false;message_="Operation resumed.";timer_.Reset();last_=now;break;
            }
            default:break;
        }
    }
};
}

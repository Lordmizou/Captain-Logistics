#pragma once
// DLL-owned presentation. Uses ABI 1.1's existing tile, pair/bar and hold
// schematic primitives. No host renderer changes, no per-frame native work.
#include "captain_logistics_policy.h"
#include "logistics_abi.h"
#include <charconv>
#include <cstdio>
#include <numeric>
#include <utility>
namespace CaptainLogistics {
namespace Layout {
struct Block {
    LogisticsABI::BlockKind kind;
    std::string text,value,target;
    float fraction=-1.f,fill=0.f,stage=0.f;
    explicit Block(LogisticsABI::BlockKind k,std::string t={},std::string v={},std::string to={},float f=-1.f):kind(k),text(std::move(t)),value(std::move(v)),target(std::move(to)),fraction(f){}
};
inline Block Heading(std::string t){return Block(LogisticsABI::Heading,std::move(t));}
inline Block Note(std::string t){return Block(LogisticsABI::Note,std::move(t));}
inline Block Pair(std::string t,std::string v,float f=-1.f){return Block(LogisticsABI::Pair,std::move(t),std::move(v),{},f);}
inline Block Link(std::string t,std::string to,std::string sub={}){return Block(LogisticsABI::Link,std::move(t),std::move(sub),std::move(to));}
}
inline std::string FreightKG(double mass){if(!std::isfinite(mass))return "--";char s[48];std::snprintf(s,sizeof(s),"%.0f kg",mass);return s;}
inline std::string FreightTime(int seconds){seconds=std::max(0,seconds);char s[32];std::snprintf(s,sizeof(s),"%02d:%02d",seconds/60,seconds%60);return s;}
inline std::string FreightStateName(int stage){return stage<=10?"LOADING":stage==11?"IN TRANSIT":stage<=21?"UNLOADING":stage==22?"RECEIPT PENDING":stage==23?"PAYMENT REVIEW":"DELIVERY COMPLETE";}
inline std::string ShortGood(int g){return g==0?"Medical":g==1?"Broadcast":"Industrial";}
inline std::string Credits(int n){return std::to_string(n)+" CR";}
inline std::string ShipHold(const Observation& o){return o.ready?FreightKG(std::max(0.0,o.capacity-o.used))+" free":"Unavailable";}
inline std::string Route(const Job& j){return std::string(Ports[j.origin].name)+" > "+Ports[j.destination].name;}
inline std::string RouteClass(const Job& j){return j.local?"LOCAL":TradeLane(j.origin,j.destination)?"TRADE LANE":"INTERSYSTEM";}
inline std::optional<int> ParseNumber(std::string_view s){int i=0;const auto r=std::from_chars(s.data(),s.data()+s.size(),i);if(r.ec!=std::errc{}||r.ptr!=s.data()+s.size()||i<0)return {};return i;}
inline std::string BoardPage(int page){return "@cc:freight-detail:board:"+std::to_string(page);}
inline std::string RoutePage(int dest,int page){return "@cc:freight-detail:route:"+std::to_string(dest)+":"+std::to_string(page);}
inline Layout::Block FreightGraphic(const State& s){
    Layout::Block b{LogisticsABI::Graphic};b.text=FreightStateName(s.stage);
    const auto aboard=Expected(s);b.value=std::to_string(aboard)+" / "+std::to_string(s.job.units)+" kg aboard";
    b.fill=float(aboard)/float(s.job.units);b.stage=float(s.stage);return b;
}
inline Layout::Block HoldGraphic(const Observation& o){
    Layout::Block b{LogisticsABI::Graphic};b.text="CARGO HOLD";b.value=FreightKG(o.used)+" / "+FreightKG(o.capacity);
    b.fill=o.capacity>0?float(std::clamp(o.used/o.capacity,0.0,1.0)):0.f;return b;
}
inline std::vector<Layout::Block> MakeFreightPage(const std::string& id,const Observation& o,bool fault,int remaining,const std::string& message){
    using namespace Layout;
    const auto home=Link("Freight home","captainlogistics:home");
    const auto track=Link("Active shipment","@cc:freight-active");
    const auto board=Link("Contracts","@cc:freight-board");
    const auto manifest=Link("Cargo hold","@cc:freight-manifest");
    const auto history=Link("Delivery record","@cc:freight-history");
    const auto state=Decode(o.marker);
    const bool action=id.starts_with("@cc:freight-accept:")||id=="@cc:freight-archive"||id=="@cc:freight-abort-go"||id=="@cc:freight-resume";
    std::vector<Block> b;
    auto warning=[&]{
        if(!o.ready)b.push_back(Note(o.status.empty()?"Home ship unavailable. Service resumes when verified.":o.status));
        else if(o.marker&&!ManifestMatches(o))b.push_back(Note("Manifest mismatch. Restore freight; transfers blocked."));
        else if(fault)b.push_back(Note("Operation paused. Verify the manifest."));
        else if(o.docked)b.push_back(Note("Orbital freight not available."));
        else if(o.landed&&o.port<0)b.push_back(Note("Port not supported: "+o.place));
    };
    auto addActive=[&]{
        if(!state){b.push_back(Note("No active shipment"));b.push_back(board);return;}
        const auto& s=*state;
        b.push_back(Heading(std::string(Goods[s.job.good].name)));
        b.push_back(Note(Route(s.job)));
        b.push_back(FreightGraphic(s));
        if(s.stage<=10||(s.stage>=12&&s.stage<=21)){
            const bool running=!fault&&Timed(Automatic(o));
            b.push_back(Pair(running?"Remaining":"Paused",FreightTime(remaining),1.f-float(std::clamp(remaining,0,Duration(s.job)))/float(Duration(s.job))));
            b.push_back(Pair("Transfer stages",std::to_string(DoneBatches(s))+" / "+std::to_string(BatchCount(s.job))));
        }else if(s.stage==11){b.push_back(Note("Freight secured. Manual landing at destination."));
            if(!fault&&!o.docked&&ManifestMatches(o))b.push_back(Link("Automatic flight","@cc:freight-autopilot","Takeoff / jump / cruise"));
            b.push_back(Link("Navigation","captainnav:home"));}
        else if(s.stage==22)b.push_back(Note("Receipt pending at destination."));
        else if(s.stage==23)b.push_back(Note("Payment needs review. No automatic retry."));
        else{b.push_back(Pair("Paid to hold",Credits(s.job.reward)));b.push_back(Link("Archive receipt","@cc:freight-archive","New contracts"));}
        if(s.stage<24)b.push_back(Pair("Contract value",Credits(s.job.reward)));
        if(fault&&s.stage!=23)b.push_back(Link("Verify / resume","@cc:freight-resume"));
        else if(Prepare(o,Kind::Abort))b.push_back(Link("Cancel shipment","@cc:freight-abort"));
    };
    if(action){
        b={Heading("PORT OPERATIONS"),Note(message.empty()?"Review shipment status.":message)};
        b.push_back(state?track:board);b.push_back(home);return b;
    }
    if(id=="@cc:freight-board"||id.starts_with("@cc:freight-detail:board:")){
        b.push_back(Heading("FREIGHT EXCHANGE"));
        b.push_back(Note((Service(o)?std::string(Ports[o.port].name):"OFFLINE")+" | "+ShipHold(o)));
        if(state){b.push_back(Note("Finish or archive the current shipment first."));b.push_back(track);}
        else if(!Service(o)||!ManifestMatches(o)||fault){warning();}
        else{
            auto jobs=Board(o);std::vector<int> dests;
            for(const auto& j:jobs)if(std::find(dests.begin(),dests.end(),j.destination)==dests.end())dests.push_back(j.destination);
            constexpr int per=4;const int last=dests.empty()?0:int((dests.size()-1)/per);
            auto requested=id=="@cc:freight-board"?std::optional<int>{0}:ParseNumber(std::string_view(id).substr(std::string_view("@cc:freight-detail:board:").size()));
            const int page=std::clamp(requested.value_or(0),0,last);
            if(dests.empty())b.push_back(Note("No freight fits the available hold."));
            else{
                b.push_back(Note(std::to_string(jobs.size())+" repeatable offers | Routes "+std::to_string(page+1)+"/"+std::to_string(last+1)));
                for(int i=page*per;i<std::min(int(dests.size()),(page+1)*per);++i){
                    const int d=dests[i];const auto first=std::find_if(jobs.begin(),jobs.end(),[&](const Job& j){return j.destination==d;});
                    const auto n=std::count_if(jobs.begin(),jobs.end(),[&](const Job& j){return j.destination==d;});
                    b.push_back(Link(Ports[d].name,RoutePage(d,0),RouteClass(*first)+" | "+std::to_string(n)+" jobs"));
                }
                if(page<last)b.push_back(Link("More routes",BoardPage(page+1),std::to_string(page+2)+" / "+std::to_string(last+1)));
                if(page>0)b.push_back(Link("Prev routes",BoardPage(page-1)));
            }
        }
        b.push_back(home);return b;
    }
    if(id.starts_with("@cc:freight-detail:route:")){
        auto args=std::string_view(id).substr(std::string_view("@cc:freight-detail:route:").size());const auto colon=args.find(':');
        auto dest=colon==std::string_view::npos?std::optional<int>{}:ParseNumber(args.substr(0,colon));
        auto requested=colon==std::string_view::npos?std::optional<int>{}:ParseNumber(args.substr(colon+1));
        if(!dest||*dest>=PortCount||!requested){return {Note("Unknown route."),board,home};}
        b.push_back(Heading(Ports[*dest].name));
        b.push_back(Note(std::string(Ports[*dest].system)+" | "+ShipHold(o)));
        auto jobs=Board(o);jobs.erase(std::remove_if(jobs.begin(),jobs.end(),[&](const Job& j){return j.destination!=*dest;}),jobs.end());
        // Group sizes of the same cargo together. Three job cards per page;
        // two-column host tiles keep all choices visible without a long list.
        std::stable_sort(jobs.begin(),jobs.end(),[](const Job& a,const Job& c){return a.good==c.good?a.tier<c.tier:a.good<c.good;});
        constexpr int per=3;const int last=jobs.empty()?0:int((jobs.size()-1)/per);const int page=std::clamp(*requested,0,last);
        if(jobs.empty()||fault){b.push_back(Note("No available offers."));warning();}
        else{
            b.push_back(Note(RouteClass(jobs.front())+" | Offers "+std::to_string(page+1)+"/"+std::to_string(last+1)));
            for(int i=page*per;i<std::min(int(jobs.size()),(page+1)*per);++i){const auto& j=jobs[i];
                b.push_back(Link(ShortGood(j.good)+" / "+TierName(j),"@cc:freight-detail:"+std::to_string(j.code),std::to_string(j.units)+" kg | "+Credits(j.reward)));}
            if(page<last)b.push_back(Link("More freight",RoutePage(*dest,page+1)));
            if(page>0)b.push_back(Link("Prev freight",RoutePage(*dest,page-1)));
        }
        b.push_back(board);return b;
    }
    if(id.starts_with("@cc:freight-detail:")){
        auto code=ParseNumber(std::string_view(id).substr(std::string_view("@cc:freight-detail:").size()));
        const auto j=code?DecodeJob(*code):std::optional<Job>{};
        if(!j)return {Note("Unknown contract."),board,home};
        b={Heading(std::string(Goods[j->good].name)+" / "+TierName(*j)),Note(Route(*j)),Pair("Client",Goods[j->good].client),Pair("Cargo",std::to_string(j->units)+" kg"),Pair("Reward",Credits(j->reward)),Pair("Load / unload",FreightTime(Duration(*j))+" each"),Note(RouteClass(*j)+" | "+ShipHold(o))};
        if(!fault&&Prepare(o,Kind::Accept,j->code))b.push_back(Link("Accept shipment","@cc:freight-accept:"+std::to_string(j->code),"Begin loading"));
        else b.push_back(Note("Offer unavailable."));
        b.push_back(Link("Route offers",RoutePage(j->destination,0)));return b;
    }
    if(id=="@cc:freight-active"){
        addActive();warning();b.push_back(home);return b;
    }
    if(id=="@cc:freight-manifest"){
        b.push_back(Heading("HOLD STATUS"));
        if(o.ready){b.push_back(HoldGraphic(o));const int freight=std::accumulate(o.cargo.begin(),o.cargo.end(),0);
            b.push_back(Pair("Contract freight",FreightKG(freight)));b.push_back(Pair("General cargo",FreightKG(std::max(0.0,o.used-freight))));b.push_back(Pair("Free space",FreightKG(std::max(0.0,o.capacity-o.used))));
            if(state&&state->stage<=10)b.push_back(Pair("Still to load",FreightKG(state->job.units-Expected(*state))));}
        warning();b.push_back(track);b.push_back(home);return b;
    }
    if(id=="@cc:freight-abort")return {Heading("CANCEL SHIPMENT"),Note("Return tracked freight at port. No payment."),Link("Confirm cancel","@cc:freight-abort-go"),track};
    if(id=="@cc:freight-history"){
        b={Heading("DELIVERY RECORD"),Pair("Completed",o.completed>=0?std::to_string(o.completed):"--")};
        if(state&&state->stage==24)b.push_back(Link("Latest receipt","@cc:freight-active",Credits(state->job.reward)));
        else b.push_back(Note("Delivery counter retained in save."));
        b.push_back(board);b.push_back(home);return b;
    }
    // Dashboard: do NOT add bar/graphic blocks here, which would opt out of
    // the bridge's two-column tile renderer. Dedicated hold/active views own bars.
    b={Heading(Service(o)?"PORT CONNECTED":"PORT OFFLINE"),Note((o.shipName.empty()?std::string("Home ship"):o.shipName)+" | "+(Service(o)?Ports[o.port].name:"In transit"))};
    const auto offers=Board(o);
    b.push_back(Link("Contracts","@cc:freight-board",state?"Shipment active":std::to_string(offers.size())+" available"));
    b.push_back(Link("Active shipment","@cc:freight-active",state?FreightStateName(state->stage):"Standby"));
    b.push_back(Link("Cargo hold","@cc:freight-manifest",ShipHold(o)));
    b.push_back(Link("Delivery record","@cc:freight-history",o.completed>=0?std::to_string(o.completed)+" completed":"--"));
    warning();b.push_back(Link("Captain command","captainnav:home"));return b;
}
}

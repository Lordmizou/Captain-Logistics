#pragma once
#include "multi_freight.h"
#include "logistics_layout.h"
namespace CaptainLogistics {
inline std::string ActiveSlotPage(int slot){return "@cc:freight-detail:active:"+std::to_string(slot);}
inline std::string FreeForOffers(const Fleet& f){return f.common.ready?FreightKG(std::max(0.0,f.common.capacity-f.common.used-f.Reserved()))+" unreserved":"Unavailable";}
template<class Remaining> std::vector<Layout::Block> MakeFleetPage(const std::string& id,const Fleet& f,bool fault,Remaining remaining,const std::string& message){
    using namespace Layout;
    auto home=Link("Freight home","captainlogistics:home"),board=Link("Contracts","@cc:freight-board"),active=Link("Active shipments","@cc:freight-active");
    auto warning=[&](auto& b){if(!f.common.ready)b.push_back(Note(f.common.status.empty()?"Home ship unavailable.":f.common.status));else if(!f.Consistent())b.push_back(Note("Manifest mismatch: restore all freight."));else if(fault)b.push_back(Note("Transfers paused: "+message));};
    const int free=f.FreeSlot(),service=f.ServiceSlot();
    if(id=="@cc:freight-active"){
        std::vector<Block> b{Heading("ACTIVE SHIPMENTS"),Note(std::to_string(f.ActiveCount())+" / 4 slots | "+FreeForOffers(f))};
        for(int i=0;i<Slots;++i){auto s=Decode(f.marker[i]);if(!s)continue;
            const bool queued=s->stage<=10&&i!=service;
            const std::string status=queued?"QUEUED":FreightStateName(s->stage);
            b.push_back(Link(std::to_string(i+1)+" / "+Ports[s->job.destination].name,ActiveSlotPage(i),ShortGood(s->job.good)+" | "+std::to_string(s->job.units)+" kg | "+status));}
        if(f.ActiveCount()==0)b.push_back(Note("No shipments accepted."));
        b.push_back(board);b.push_back(home);warning(b);return b;
    }
    if(id.starts_with("@cc:freight-detail:active:")){
        auto n=ParseNumber(std::string_view(id).substr(std::string_view("@cc:freight-detail:active:").size()));
        if(!n||*n>=Slots||!Decode(f.marker[*n]))return {Note("Shipment no longer active."),active,home};
        int i=*n;auto s=*Decode(f.marker[i]);auto o=f.Slot(i);
        auto b=MakeFreightPage("@cc:freight-active",o,fault||!f.Consistent(),remaining(i),message);
        for(auto& x:b){
            if(x.target=="@cc:freight-autopilot"){
                if(f.DepartureReady()&&!fault)x.target+=":"+std::to_string(o.marker);
                else x=Note("Finish port operations for all shipments before departure.");
            }else if(x.target=="@cc:freight-archive"||x.target=="@cc:freight-resume")x.target+=":"+std::to_string(o.marker);
            else if(x.target=="@cc:freight-abort")x.target="@cc:freight-detail:cancel:"+std::to_string(o.marker);
            if(x.kind==LogisticsABI::Pair&&x.text=="Remaining"&&service!=i&&Timed(Automatic(o)))x.text="Queued / remaining";
        }
        b.push_back(active);return b;
    }
    if(id.starts_with("@cc:freight-detail:cancel:")){
        auto n=ParseNumber(std::string_view(id).substr(std::string_view("@cc:freight-detail:cancel:").size()));
        if(n)for(int i=0;i<Slots;++i)if(f.marker[i]==*n&&FleetPrepare(f,i,Kind::Abort))return {Heading("CANCEL SHIPMENT"),Note("Return this shipment only. No payment."),Link("Confirm cancel","@cc:freight-abort-go:"+std::to_string(*n)),active};
        return {Note("Shipment changed. Reopen its status."),active};
    }
    if(id=="@cc:freight-manifest"){
        std::vector<Block> b{Heading("HOLD STATUS")};
        if(f.common.ready){b.push_back(HoldGraphic(f.common));b.push_back(Pair("Freight aboard",FreightKG(f.Freight())));b.push_back(Pair("Reserved / not loaded",FreightKG(f.Reserved())));b.push_back(Pair("General cargo",FreightKG(std::max(0.0,f.common.used-f.Freight()))));b.push_back(Pair("Unreserved capacity",FreeForOffers(f)));}
        warning(b);b.push_back(active);b.push_back(home);return b;
    }
    if(id=="@cc:freight-history"){
        std::vector<Block> b{Heading("DELIVERY RECORD"),Pair("Completed",f.common.completed<0?"--":std::to_string(f.common.completed))};
        for(int i=0;i<Slots;++i){auto s=Decode(f.marker[i]);if(s&&s->stage==24)b.push_back(Link(Ports[s->job.destination].name,ActiveSlotPage(i),Credits(s->job.reward)+" paid to hold"));}
        b.push_back(active);b.push_back(home);return b;
    }
    if(id.starts_with("@cc:freight-accept:")||id.starts_with("@cc:freight-archive")||id.starts_with("@cc:freight-abort-go")||id.starts_with("@cc:freight-resume")){
        return {Heading("PORT OPERATIONS"),Note(message.empty()?"Review shipment status.":message),active,board,home};
    }
    if(id=="@cc:freight-board"||id.starts_with("@cc:freight-detail:")){
        if(free<0)return {Heading("ALL FOUR SLOTS OCCUPIED"),Note("Archive completed receipts or finish a shipment."),active,home};
        auto o=f.Slot(free);o.ready=o.ready&&f.Consistent();
        // Board filters against the already reserved cargo; the display must
        // show unreserved capacity rather than claim physical cargo is loaded.
        auto b=MakeFreightPage(id,o,fault,0,message);
        for(auto& x:b)if(x.kind==LogisticsABI::Note){auto suffix=ShipHold(o);auto at=x.text.find(suffix);if(at!=std::string::npos)x.text.replace(at,suffix.size(),FreeForOffers(f));}
        return b;
    }
    std::vector<Block> b{Heading(f.common.ready&&f.common.landed&&f.common.port>=0?"PORT CONNECTED":"PORT OFFLINE"),Note((f.common.shipName.empty()?std::string("Home ship"):f.common.shipName)+" | "+(f.common.port>=0&&f.common.port<PortCount?Ports[f.common.port].name:"In transit"))};
    const auto offers=FleetBoard(f);
    b.push_back(Link("Contracts","@cc:freight-board",std::to_string(offers.size())+" available"));
    b.push_back(Link("Active shipments","@cc:freight-active",std::to_string(f.ActiveCount())+" / 4 slots"));
    b.push_back(Link("Cargo hold","@cc:freight-manifest",FreeForOffers(f)));
    b.push_back(Link("Delivery record","@cc:freight-history",f.common.completed>=0?std::to_string(f.common.completed)+" completed":"--"));
    warning(b);b.push_back(Link("Captain command","captainnav:home"));return b;
}
}

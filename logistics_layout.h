// DLL-owned presentation. No native calls and no host UI types.
#pragma once
#include <charconv>
#include <cstdio>
namespace CaptainLogistics {
namespace Freight=CaptainLogistics;
namespace Layout {
struct Block {
    LogisticsABI::BlockKind kind;
    std::string text,value,target;
    float fraction=-1.f,fill=0.f,stage=0.f;
    explicit Block(LogisticsABI::BlockKind k,std::string t={},std::string v={},std::string to={},float f=-1.f):kind(k),text(std::move(t)),value(std::move(v)),target(std::move(to)),fraction(f){}
};
inline Block Heading(std::string t){return Block(LogisticsABI::Heading,std::move(t));}
inline Block Paragraph(std::string t){return Block(LogisticsABI::Paragraph,std::move(t));}
inline Block Note(std::string t){return Block(LogisticsABI::Note,std::move(t));}
inline Block Pair(std::string t,std::string v,float f=-1.f){return Block(LogisticsABI::Pair,std::move(t),std::move(v),{},f);}
inline Block Link(std::string t,std::string to,std::string sub={}){return Block(LogisticsABI::Link,std::move(t),std::move(sub),std::move(to));}
}
// Presentation only: all mutations and timing occur in the separate Logistics DLL.
inline std::string FreightKG(double mass){if(!std::isfinite(mass))return "Unavailable";char s[48];std::snprintf(s,sizeof(s),"%.1f kg",mass);return s;}
inline std::string FreightTime(int seconds){char s[32];std::snprintf(s,sizeof(s),"%02d:%02d",seconds/60,seconds%60);return s;}
inline std::string FreightStateName(int stage){
    return stage<=10?"LOADING":stage==11?"IN TRANSIT":stage<=21?"UNLOADING":stage==22?"RECEIPT PENDING":stage==23?"PAYMENT REVIEW":"DELIVERY COMPLETE";
}
inline Layout::Block FreightGraphic(const Freight::State& s){
    Layout::Block b{LogisticsABI::Graphic};b.text=FreightStateName(s.stage);
    const auto remaining=Freight::Expected(s);b.value=std::to_string(remaining)+" / "+std::to_string(s.job.units)+" kg aboard";
    b.fill=float(remaining)/float(s.job.units);b.stage=float(s.stage);return b;
}
inline std::vector<Layout::Block> MakeFreightPage(const std::string& id,const Observation& g_freight,bool g_freightFault,int g_freightRemaining,const std::string& g_freightMessage){
    const auto back=Layout::Link("Freight home","captainlogistics:home");
    const auto active=Layout::Link("Track active contract","@cc:freight-active","Live loading, manifest and delivery");
    const bool action=id.starts_with("@cc:freight-accept:")||id=="@cc:freight-archive"||id=="@cc:freight-abort-go"||id=="@cc:freight-resume";
    if(action)return {Layout::Heading("PORT OPERATIONS"),Layout::Paragraph(g_freightMessage.empty()?"Review the current contract.":g_freightMessage),active,back};
    auto state=Freight::Decode(g_freight.marker);
    std::vector<Layout::Block> b;
    const auto cargoBar=[&]{if(g_freight.ready)b.push_back(Layout::Pair("Ship cargo",FreightKG(g_freight.used)+" / "+FreightKG(g_freight.capacity),g_freight.capacity>0?float(std::clamp(g_freight.used/g_freight.capacity,0.0,1.0)):0.f));};
    const auto route=[&](const Freight::Job& j){b.push_back(Layout::Pair("Origin",Freight::Ports[j.origin].name));b.push_back(Layout::Pair("Destination",std::string(Freight::Ports[j.destination].name)+" / "+Freight::Ports[j.destination].system));};
    const auto showJob=[&](const Freight::Job& j){b.push_back(Layout::Heading(Freight::Goods[j.good].name));b.push_back(Layout::Pair("Client",Freight::Goods[j.good].client));route(j);b.push_back(Layout::Pair("Shipment",std::to_string(j.units)+" kg"));b.push_back(Layout::Pair("Contract value",std::to_string(j.reward)+" CR"));b.push_back(Layout::Note(j.local?"IN-SYSTEM CONTRACT":"INTERSYSTEM CONTRACT"));};
    if(id=="@cc:freight-board"){
        b={Layout::Heading("PORT FREIGHT EXCHANGE"),Layout::Note("Independent contracts / real ship inventory")};cargoBar();
        if(!Freight::Service(g_freight))b.push_back(Layout::Paragraph("Board your home ship at a supported planetary port to browse jobs."));
        else if(state)b.push_back(active);
        else if(!Freight::ManifestMatches(g_freight))b.push_back(Layout::Note("Freight inventory needs reconciliation."));
        else {const auto offers=Freight::Board(g_freight);if(offers.empty())b.push_back(Layout::Note("No shipment fits the free cargo space."));for(const auto& j:offers)
            b.push_back(Layout::Link(std::string(Freight::Goods[j.good].name)+" to "+Freight::Ports[j.destination].name,"@cc:freight-detail:"+std::to_string(j.code),std::to_string(j.units)+" kg | "+std::to_string(j.reward)+" CR | "+(j.local?"LOCAL":"INTERSYSTEM")));}
    }else if(id.starts_with("@cc:freight-detail:")){
        const auto v=std::string_view(id).substr(std::string_view("@cc:freight-detail:").size());int code=0;auto parsed=std::from_chars(v.data(),v.data()+v.size(),code);
        const auto job=parsed.ec==std::errc{}&&parsed.ptr==v.data()+v.size()?Freight::DecodeJob(code):std::optional<Freight::Job>{};
        if(job){showJob(*job);b.push_back(Layout::Pair("Port operations","02:00 load / 02:00 unload"));cargoBar();
            if(!g_freightFault&&Freight::Prepare(g_freight,Freight::Kind::Accept,job->code))b.push_back(Layout::Link("Accept and load","@cc:freight-accept:"+std::to_string(job->code),"Start a two-minute loading operation"));
            else b.push_back(Layout::Note("Offer unavailable. Return to the exchange."));}
        b.push_back(Layout::Link("Back to contracts","@cc:freight-board"));
    }else if(id=="@cc:freight-active"||id=="@cc:freight-manifest"){
        b.push_back(Layout::Heading("CARGO CONTROL / MANIFEST"));
        if(!state)b.push_back(Layout::Note("No active contract."));
        else{
            b.push_back(FreightGraphic(*state));showJob(state->job);cargoBar();
            if(state->stage<=10||(state->stage>=12&&state->stage<=21)){
                const bool running=!g_freightFault&&Freight::Timed(Freight::Automatic(g_freight));
                b.push_back(Layout::Pair(running?"Transfer remaining":"Transfer paused",FreightTime(g_freightRemaining)));
                b.push_back(Layout::Pair("Batches verified",std::to_string(Freight::DoneBatches(*state))+" / 10",float(Freight::DoneBatches(*state))/10.f));
                b.push_back(Layout::Note(running?"Cargo transfers automatically in 10% batches.":"Return aboard at the correct port; verify free space and freight."));
            }else if(state->stage==11){b.push_back(Layout::Note("Departure cleared. Land at the destination; unloading starts automatically."));b.push_back(Layout::Link("Open navigation","captainnav:home","Fly using the normal Cruise / Grav controls"));}
            else if(state->stage==22)b.push_back(Layout::Note("All freight removed. Payment awaits a verified destination port."));
            else if(state->stage==23)b.push_back(Layout::Note("Payment needs manual review. Check cargo and wallet; no automatic retry."));
            else {b.push_back(Layout::Pair("Paid to ship cargo",std::to_string(state->job.reward)+" CR"));b.push_back(Layout::Link("Archive receipt","@cc:freight-archive","Return to the exchange"));}
            if(Freight::Prepare(g_freight,Freight::Kind::Abort))b.push_back(Layout::Link("Cancel contract","@cc:freight-abort","Return freight at port; no reward"));
        }
        if(g_freightFault)b.push_back(Layout::Link("Verify and resume","@cc:freight-resume"));
    }else if(id=="@cc:freight-abort"){
        b={Layout::Heading("CANCEL CONTRACT"),Layout::Paragraph("Return only tracked freight to the port. No credits will be paid."),Layout::Link("Confirm cancellation","@cc:freight-abort-go"),active};
    }else if(id=="@cc:freight-history"){
        b={Layout::Heading("DELIVERY RECORD"),Layout::Pair("Completed deliveries",g_freight.completed>=0?std::to_string(g_freight.completed):"Unavailable"),Layout::Note("The first version retains a save-backed delivery count and the current receipt. Detailed historical invoices are not yet stored.")};if(state&&state->stage>=22)b.push_back(active);
    }else{
        b={Layout::Heading("PORT LOGISTICS NETWORK"),Layout::Pair("Ship",g_freight.shipName.empty()?"Board your ship":g_freight.shipName),Layout::Pair("Port",Freight::Service(g_freight)?Freight::Ports[g_freight.port].name:"Not connected")};cargoBar();
        b.push_back(Layout::Note(state?FreightStateName(state->stage):"No active contract"));
        b.push_back(Layout::Link("Browse contracts","@cc:freight-board","Local and intersystem freight"));b.push_back(active);b.push_back(Layout::Link("Cargo manifest","@cc:freight-manifest","Physical hold and shipment status"));b.push_back(Layout::Link("Delivery record","@cc:freight-history","Completed deliveries"));
    }
    if(!g_freight.status.empty()&&!g_freight.ready)b.push_back(Layout::Note(g_freight.status));
    if(g_freight.ready&&g_freight.port<0&&g_freight.landed)b.push_back(Layout::Note("Port not recognized: "+g_freight.place+" / "+g_freight.body+". No transfer authorized."));
    if(g_freight.ready&&g_freight.docked)b.push_back(Layout::Note("Orbital station freight is not enabled in 0.1."));
    if(g_freight.ready&&!Freight::ManifestMatches(g_freight))b.push_back(Layout::Note("Manifest mismatch: transfers and payment blocked. Do not edit the manifest items."));
    if(!g_freightMessage.empty())b.push_back(Layout::Note(g_freightMessage));
    if(id=="@cc:freight-home")b.push_back(Layout::Link("Back to Captain","captainnav:home"));else b.push_back(back);
    return b;
}

}

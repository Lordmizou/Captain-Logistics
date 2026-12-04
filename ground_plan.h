#pragma once
#include "logistics_abi.h"
#include "captain_logistics_policy.h"
namespace CaptainLogistics {
// No native effects. A positive return gives a known desired scene, including
// zero to clean up. Zero means no trustworthy view yet; preserve previous scene.
inline bool GroundPlan(const LogisticsABI::View& v,std::uint32_t& phase,std::uint32_t& mask) {
    phase=mask=0;
    if(v.version!=LogisticsABI::Version||v.size!=sizeof(v)||v.marker<0)return false;
    if(!v.marker||v.fault)return true;
    const auto s=Decode(v.marker);
    if(!s)return true;
    const bool load=s->stage<=10, unload=s->stage>=12&&s->stage<=21;
    if(!load&&!unload)return true;
    if(!v.ready)return false;
    if(!v.landed||v.docked||!v.ship||!v.location||v.port!=(load?s->job.origin:s->job.destination))return true;
    phase=load?1:2;
    const bool midpoint=DoneBatches(*s)*2>=BatchCount(s->job);
    // Two techs, one or three pallets. The final transfer ends the scene.
    mask=(load?!midpoint:midpoint)?31u:7u;
    return true;
}
inline bool FreightRoute(const LogisticsABI::View& v,LogisticsABI::RouteRequest& out) {
    if(v.version!=LogisticsABI::Version||v.size!=sizeof(v)||out.version!=LogisticsABI::Version||out.size!=sizeof(out))return false;
    out={};
    const auto state=Decode(v.marker);
    if(!v.ready||!v.ship||v.docked||v.fault||!state||state->stage!=11)return false;
    if(v.completed<0||v.shipCredits<0||v.playerCredits<0||!std::isfinite(v.used)||!std::isfinite(v.capacity)||v.used<0||v.capacity<0)return false;
    for(int i=0;i<GoodsCount;++i)if(v.cargo[i]!=(i==state->job.good?Expected(*state):0))return false;
    const auto& d=Ports[state->job.destination];
    auto copy=[](auto& buffer,const char* value){const auto n=std::char_traits<char>::length(value);if(n>=sizeof(buffer))return false;std::copy_n(value,n+1,buffer);return true;};
    if(!copy(out.system,d.system)||!copy(out.body,d.body)||!copy(out.destination,d.name)){out={};return false;}
    out.ship=v.ship;out.marker=v.marker;return true;
}

}

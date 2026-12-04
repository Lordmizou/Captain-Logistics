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
}

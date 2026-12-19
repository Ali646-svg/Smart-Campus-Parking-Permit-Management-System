#include "Services.h"
#include <algorithm>
#include <tuple>
namespace campus {
struct Credential { Text plate;int owner=0; };
static int ownerOf(const State& d,const Text& plate) {auto it=d.vehicles.find(plate);return it==d.vehicles.end()?0:it->second.owner;}
static Credential entryCredential(const State& d,const Text& zone,const Text& method,Text token,Time now) {
    std::vector<const Permit*> matches;Text plate;
    if(method=="Plate"){
        plate=normalizePlate(token);int owner=ownerOf(d,plate);
        for(const auto& [id,g]:d.guests)if(g.plate==plate)matches.push_back(&g);
        if(owner)for(const auto& [id,p]:d.permits)if(p.owner==owner)matches.push_back(&p);
    }else{
        for(const auto& [id,g]:d.guests)if(!g.qr.empty()&&g.qr==token)matches.push_back(&g);
        for(const auto& [id,p]:d.permits)if(!p.qr.empty()&&p.qr==token)matches.push_back(&p);
    }
    if(matches.empty())throw RuleError("Unknown or unreadable credential. Use manual verification if needed.");
    auto rank=[&](const Permit* p){return std::make_tuple(p->isActive(now),p->zone==zone,p->startDate<=dateOf(now),p->issueDate);};
    auto p=*std::max_element(matches.begin(),matches.end(),[&](const Permit* a,const Permit* b){return rank(a)<rank(b);});
    if(method=="QR")plate=p->plate;
    bool guest=dynamic_cast<const GuestPermit*>(p)!=nullptr;
    if(guest){
        if(p->isExpired(now))throw RuleError("Expired Guest Pass.");
        if(!p->isActive(now))throw RuleError("Guest pass is not valid on this date.");
    }else{
        if(p->isExpired(now)||p->status=="Expired")throw RuleError("Expired permit.");
        if(p->status=="Suspended")throw RuleError("Suspended permit.");
        if(!p->isActive(now))throw RuleError("Permit is not Active for this semester.");
        auto u=d.users.find(p->owner);if(u==d.users.end()||!u->second->isActive())throw RuleError("Permit holder account is inactive.");
    }
    if(p->zone!=zone)throw RuleError("Wrong Zone.");
    return {plate,guest?0:p->owner};
}
static Text exitPlate(const State& d,const Text& zone,const Text& method,const Text& token) {
    auto inside=presentPlates(d);Text plate;
    if(method=="Plate")plate=normalizePlate(token);
    else{
        for(const auto& [id,g]:d.guests)if(!g.qr.empty()&&g.qr==token)plate=g.plate;
        if(plate.empty())for(const auto& [id,p]:d.permits)if(!p.qr.empty()&&p.qr==token){
            plate=p.plate;for(const auto& [pr,z]:inside)if(ownerOf(d,pr)==p.owner){plate=pr;break;}break;
        }
        if(plate.empty())throw RuleError("Unknown QR code.");
    }
    auto it=inside.find(plate);if(it==inside.end()||it->second!=zone)throw RuleError("Vehicle is not inside this zone.");
    return plate;
}
static void applyPassage(State& d,const GateEvent& e){
    auto& z=get(d.zones,e.zone,"zone");auto it=d.inside.find(e.plate);
    if(e.direction=="entry"){
        if(it!=d.inside.end())throw RuleError("Vehicle already inside.");
        z.recordEntry();d.inside[e.plate]=e.zone;
    }else{
        if(it==d.inside.end()||it->second!=e.zone)throw RuleError("Vehicle not inside this zone.");
        z.recordExit();d.inside.erase(it);
    }
}
GateDecision GateService::scan(int uid,const Text& zone,const Text& direction,const Text& method,Text token,bool manual) {
    auto now=clock();return repo.write([&](State& d){
        actor(d,uid,"gate");refresh(d,now);Credential credential;
        try {
            if((direction!="entry"&&direction!="exit")||(method!="Plate"&&method!="QR"))throw RuleError("Invalid gate direction or scan method.");
            const auto& z=get(d.zones,zone,"zone");
            if(z.mode=="Closed"&&direction=="entry")throw RuleError("Zone is Closed.");
            if(z.mode=="Manual"&&!manual)throw RuleError("System offline: security must use manual mode.");
            token=required(token,"Credential");
            if(direction=="entry"){
                credential=entryCredential(d,zone,method,token,now);auto inside=presentPlates(d);
                if(inside.count(credential.plate))throw RuleError("Vehicle already inside.");
                for(const auto& [id,e]:d.reservations)if(e.direction=="entry"&&e.state=="Reserved"){
                    if(e.plate==credential.plate)throw RuleError("Vehicle already has a pending entry reservation.");
                    if(credential.owner&&e.owner==credential.owner)throw RuleError("Another linked vehicle is already inside or reserved.");
                }
                if(credential.owner)for(const auto& [plate,where]:inside)if(ownerOf(d,plate)==credential.owner)throw RuleError("Another linked vehicle is already inside or reserved.");
                if(effectiveOccupancy(d,zone)+reservedCount(d,zone)>=z.capacity)throw RuleError("Zone is Full.");
            }else{
                credential.plate=exitPlate(d,zone,method,token);credential.owner=ownerOf(d,credential.plate);
                for(const auto& [id,e]:d.reservations)if(e.plate==credential.plate&&e.direction=="exit"&&e.state=="Reserved")throw RuleError("Exit already reserved.");
            }
        }catch(const RuleError& e){d.denials.push_back({zone,timestamp(now),e.what()});return GateDecision{false,e.what(),""};}
        GateEvent e;e.id=nextId(d,"GATE");e.plate=credential.plate;e.owner=credential.owner;e.zone=zone;e.direction=direction;e.method=method;
        e.manual=manual;e.created=now;e.expires=now+90;d.reservations[e.id]=e;
        return GateDecision{true,"Barrier open; confirm passage.",e.id};
    });
}
Text GateService::confirm(int uid,const Text& id) {
    auto now=clock();return repo.write([&](State& d){
        actor(d,uid,"gate");refresh(d,now);auto& e=get(d.reservations,id,"reservation");
        if(e.state=="Confirmed")return Text("Already confirmed; no duplicate count.");
        if(e.state!="Reserved")throw RuleError("Reservation expired or abandoned.");
        e.state="Confirmed";e.confirmedAt=timestamp(now);
        if(e.manual||get(d.zones,e.zone,"zone").mode=="Manual"||!d.manualQueue.empty()){
            d.manualQueue.push_back(e);return Text("Manual passage logged; pending reconciliation.");
        }
        applyPassage(d,e);d.gateEvents.push_back(e);return Text("Passage confirmed; occupancy updated.");
    });
}
void GateService::abandon(int uid,const Text& id){
    repo.write([&](State& d){actor(d,uid,"gate");refresh(d,clock());auto& e=get(d.reservations,id,"reservation");if(e.state!="Reserved")throw RuleError("Only an unused reservation can be abandoned.");e.state="Abandoned";});
}
void GateService::setManual(int uid,const Text& zone) {
    repo.write([&](State& d){actor(d,uid,"gate");auto& z=get(d.zones,zone,"zone");if(z.mode=="Closed")throw RuleError("Closed zones cannot enter manual mode.");z.mode="Manual";});
}
int GateService::sync(int uid,const Text& zone) {
    return repo.write([&](State& d){
        actor(d,uid,"gate");auto& z=get(d.zones,zone,"zone");int count=static_cast<int>(d.manualQueue.size());
        for(const auto& e:d.manualQueue){applyPassage(d,e);d.gateEvents.push_back(e);}d.manualQueue.clear();
        if(z.mode=="Manual")z.mode="Online";
        return count;
    });
}
std::vector<ZoneInfo> GateService::dashboard() {
    repo.maintain([&](State& d){return refresh(d,clock());});auto d=repo.snapshot();std::vector<ZoneInfo> result;
    const std::map<Text,int> dist={{"AB",400},{"BA",400},{"AV",700},{"VA",700},{"BV",900},{"VB",900}};
    for(const auto& [k,z]:d.zones){
        int occupied=effectiveOccupancy(d,k),free=z.capacity-occupied,r=reservedCount(d,k);
        Text nearest;int best=1000000;
        if(free==0)for(const auto& [other,alt]:d.zones)if(other!=k&&alt.mode=="Online"&&effectiveOccupancy(d,other)+reservedCount(d,other)<alt.capacity){
            int distance=dist.at(k+other);if(distance<best){nearest=other;best=distance;}
        }
        result.push_back({k,z.mode!="Online"?z.mode:(free==0?"Full":"Available"),nearest,z.capacity,occupied,free,r,z.occupied});
    }
    return result;
}
}

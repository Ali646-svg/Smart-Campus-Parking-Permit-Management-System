#include "Services.h"
#include <algorithm>
namespace campus {
int AccountService::login(const Text& email,const Text& password) const {
    auto d=repo.snapshot();
    for(const auto& [id,p]:d.users)if(lower(p->getEmail())==lower(email)&&p->isActive()&&p->checkPassword(password))return id;
    throw RuleError("Invalid email or password.");
}
void AccountService::changePassword(int uid,const Text& old,const Text& pass) {
    repo.write([&](State& d){actor(d,uid);auto& p=d.users.at(uid);if(!p->checkPassword(old))throw RuleError("Current password is incorrect.");p->changePassword(pass);});
}
void AccountService::validateVehicle(const Text& plate,const Text& make,const Text& model,const Text& color,int year) const {
    normalizePlate(plate);required(make,"Make");required(model,"Model");required(color,"Colour");
    if(year<1900||year>std::stoi(dateOf(clock()).substr(0,4))+1)throw RuleError("Enter a valid vehicle year.");
}
static bool validGuestPlate(const State& d,const Text& plate,Time now) {
    for(const auto& [k,g]:d.guests)if(g.plate==plate&&g.status=="Active"&&!g.isExpired(now))return true;
    return false;
}
Vehicle AccountService::registerVehicle(int uid,Text plate,Text make,Text model,Text color,int year) {
    validateVehicle(plate,make,model,color,year);plate=normalizePlate(plate);make=required(make,"Make");model=required(model,"Model");color=required(color,"Colour");
    return repo.write([&](State& d){
        const auto& p=actor(d,uid,"vehicles");const auto& driver=dynamic_cast<const Driver&>(p);
        if(!sis.verify(p))throw RuleError("SIS could not verify university status.");
        if(d.vehicles.count(plate))throw RuleError("Plate already registered to a user.");
        if(validGuestPlate(d,plate,clock()))throw RuleError("Plate already has a valid guest pass.");
        if(presentPlates(d).count(plate))throw RuleError("This vehicle is currently on campus.");
        int owned=0;for(const auto& [k,v]:d.vehicles)if(v.owner==uid)++owned;driver.registerVehicle(owned);
        Vehicle v{plate,make,model,color,year,uid};d.vehicles[plate]=v;return v;
    });
}
Vehicle AccountService::updateVehicle(int uid,Text oldPlate,Text plate,Text make,Text model,Text color,int year) {
    validateVehicle(plate,make,model,color,year);oldPlate=normalizePlate(oldPlate);plate=normalizePlate(plate);
    make=required(make,"Make");model=required(model,"Model");color=required(color,"Colour");
    return repo.write([&](State& d){
        actor(d,uid,"vehicles");refresh(d,clock());auto v=get(d.vehicles,oldPlate,"vehicle");
        if(v.owner!=uid)throw RuleError("Access denied: not your vehicle.");
        if(plate!=oldPlate){
            auto present=presentPlates(d);
            if(d.vehicles.count(plate)||present.count(plate)||validGuestPlate(d,plate,clock()))throw RuleError("Plate already registered or in use.");
            if(present.count(oldPlate))throw RuleError("Cannot change an on-campus plate.");
            for(const auto& [id,e]:d.reservations)if(e.plate==oldPlate&&e.state=="Reserved")throw RuleError("Cannot change a reserved plate.");
            for(auto& [id,p]:d.permits)if(p.plate==oldPlate&&liveStatus(p.status))p.plate=plate;
            d.vehicles.erase(oldPlate);
        }
        v.updateVehicleInfo(plate,make,model,color,year);d.vehicles[plate]=v;return v;
    });
}
}

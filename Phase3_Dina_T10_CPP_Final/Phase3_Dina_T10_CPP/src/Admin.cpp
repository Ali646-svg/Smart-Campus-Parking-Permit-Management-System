#include "Services.h"
#include <algorithm>
namespace campus {
void AdminService::configureZone(int uid,const Text& name,int capacity,const Text& mode) {
    repo.write([&](State& d){
        actor(d,uid,"zones");refresh(d,clock());auto& z=get(d.zones,name,"zone");
        if(capacity<1||capacity<effectiveOccupancy(d,name)+reservedCount(d,name))throw RuleError("Capacity cannot be below current occupancy and reservations.");
        if(mode!="Online"&&mode!="Closed")throw RuleError("Select Open or Closed.");
        if(z.mode=="Manual")throw RuleError("Security must reconcile manual events first.");
        if(mode=="Closed"&&reservedCount(d,name))throw RuleError("Confirm or abandon outstanding reservations first.");
        if(name=="B"){std::map<Text,int> quotas;for(const auto& [id,p]:d.permits)if(p.zone=="B"&&liveStatus(p.status)&&++quotas[p.semester]>capacity)throw RuleError("Capacity cannot be below allocated student permits.");}
        z.capacity=capacity;z.mode=mode;
    });
}
void AdminService::addZone(int uid,const Text& name,int cap) {
    repo.write([&](State& d){actor(d,uid,"zones");if((name!="A"&&name!="B"&&name!="V")||d.zones.count(name))throw RuleError("Select a missing predefined campus zone.");if(cap<1)throw RuleError("Capacity must be positive.");d.zones[name]={name,"Online",cap,0};});
}
void AdminService::deleteZone(int uid,const Text& name) {
    repo.write([&](State& d){
        actor(d,uid,"zones");refresh(d,clock());auto& z=get(d.zones,name,"zone");
        if(z.mode!="Closed"||effectiveOccupancy(d,name)||reservedCount(d,name))throw RuleError("Only closed empty zones without reservations can be removed.");
        for(const auto& [id,p]:d.permits)if(p.zone==name&&liveStatus(p.status))throw RuleError("Resolve live credentials before removing this zone.");
        for(const auto& [id,p]:d.guests)if(p.zone==name&&liveStatus(p.status))throw RuleError("Resolve live credentials before removing this zone.");
        for(const auto& e:d.manualQueue)if(e.zone==name)throw RuleError("Reconcile manual logs first.");
        d.zones.erase(name);
    });
}
void AdminService::setFee(int uid,int amount) {
    repo.write([&](State& d){actor(d,uid,"zones");if(amount<0||amount>100000)throw RuleError("Enter integer EGP fee from 0 to 100000.");d.permitFee=amount;});
}
int AdminService::addUser(int uid,Text name,Text email,Text phone,const Text& role,const Text& password,Text dept,bool verified) {
    return repo.write([&](State& d){
        actor(d,uid,"users");name=required(name,"Name");email=lower(required(email,"Email"));phone=required(phone,"Phone");
        if(email.find('@')==Text::npos)throw RuleError("Enter a valid email.");
        for(const auto& [id,p]:d.users)if(lower(p->getEmail())==email)throw RuleError("Enter a unique valid email.");
        if(password.size()<8||password.size()>128)throw RuleError("Password must contain 8 to 128 characters.");
        if(!dept.empty())dept=required(dept,"Department");
        int id=d.users.rbegin()->first+1;d.users[id]=createPerson(role,id,name,email,phone,hashPassword(password),true,verified,dept);return id;
    });
}
void AdminService::setActive(int uid,int target,bool active){
    repo.write([&](State& d){actor(d,uid,"users");if(uid==target&&!active)throw RuleError("Cannot deactivate your own administrator account.");get(d.users,target,"user")->setActive(active);});
}
void AdminService::setRole(int uid,int target,const Text& role){
    repo.write([&](State& d){
        actor(d,uid,"users");if(uid==target)throw RuleError("Cannot change your own role.");
        const auto old=get(d.users,target,"user");if(old->role()==role)return;
        for(const auto& [id,v]:d.vehicles)if(v.owner==target)throw RuleError("Resolve driver records before changing role.");
        for(const auto& [id,p]:d.permits)if(p.owner==target)throw RuleError("Resolve driver records before changing role.");
        d.users[target]=createPerson(role,target,old->getFullName(),old->getEmail(),old->getPhone(),old->passwordRecord(),old->isActive(),old->isVerified(),old->getDepartment(),old->getStudyLevel());
    });
}
void AdminService::resetPassword(int uid,int target,const Text& password){
    repo.write([&](State& d){actor(d,uid,"users");get(d.users,target,"user")->changePassword(password);});
}
fs::path AdminService::backupDir() const {return repo.path().parent_path()/"backups";}
Text AdminService::backup(int uid){if(uid)actor(repo.snapshot(),uid,"backups");Text name="parking-"+dateOf(clock())+".txt";repo.backup(backupDir()/name);return name;}
void AdminService::dailyBackup(){auto name="parking-"+dateOf(clock())+".txt";if(!fs::exists(backupDir()/name))backup();}
std::vector<Text> AdminService::backups() const {
    std::vector<Text> r;auto dir=backupDir();if(fs::exists(dir))for(auto& e:fs::directory_iterator(dir)){
        auto name=e.path().filename().string();if(e.is_regular_file()&&name.rfind("parking-",0)==0&&e.path().extension()==".txt")r.push_back(name);
    }std::sort(r.begin(),r.end());return r;
}
void AdminService::restore(int uid,const Text& name) {
    actor(repo.snapshot(),uid,"backups");auto all=backups();if(std::find(all.begin(),all.end(),name)==all.end())throw RuleError("Select an existing backup.");repo.restore(backupDir()/name);
}
std::map<Text,int> AdminService::report(int uid) {
    repo.maintain([&](State& d){return refresh(d,clock());});auto d=repo.snapshot();actor(d,uid,"reports");
    int permits=0,unpaid=0,paid=0;
    for(const auto& [id,p]:d.permits)if(p.isActive(clock()))++permits;
    for(const auto& [id,f]:d.fines)if(f.status=="Unpaid"||f.status=="Under Appeal")unpaid+=f.amount;
    for(const auto& [id,p]:d.payments)if(p.isSuccessful())paid+=p.amount;
    return {{"Vehicles",static_cast<int>(d.vehicles.size())},{"Active permits",permits},{"Guest passes",static_cast<int>(d.guests.size())},
        {"Violations",static_cast<int>(d.fines.size())},{"Outstanding fines (EGP)",unpaid},{"Successful payments (EGP)",paid},{"Confirmed gate events",static_cast<int>(d.gateEvents.size())}};
}
}

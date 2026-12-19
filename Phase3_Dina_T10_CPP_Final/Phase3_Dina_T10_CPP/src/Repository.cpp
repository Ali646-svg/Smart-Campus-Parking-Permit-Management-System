#include "Repository.h"
#include <fstream>
#include <iomanip>
#include <sstream>
#include <limits>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
namespace campus {
State State::deepCopy() const {
    State copy=*this;
    for(auto& pair:copy.users) pair.second=pair.second->clone();
    return copy;
}
State demoState() {
    State d; int id=1;
    const std::vector<std::pair<Text,Text>> roles={{"Mariam Ali","Student"},{"Dr. Karim Hassan","FacultyStaff"},
      {"Omar Samir","SecurityOfficer"},{"Salma Ahmed","ParkingAdmin"},{"IT Administrator","SystemAdmin"},
      {"Campus Management","UniversityManagement"},{"Youssef Adel","Student"}};
    const std::vector<Text> emails={"student","faculty","security","parking","it","management","student2"};
    for(const auto& r:roles) {
        d.users[id]=createPerson(r.second,id,r.first,emails[id-1]+"@campus.demo","01000000000",
           hashPassword("Campus123!"),true,true,"Computer Science");++id;
    }
    d.zones["A"]={"A","Online",100,0};d.zones["B"]={"B","Online",200,0};d.zones["V"]={"V","Online",40,0};
    return d;
}
static void put(std::ostream& o,const Text& v) {o<<' '<<std::quoted(v);}
template<class T> static void put(std::ostream& o,const T& v) {o<<' '<<v;}
template<class... T> static void line(std::ostream& o,const Text& tag,const T&... vals) {
    o<<tag;(put(o,vals),...);o<<'\n';
}
static void get(std::istream& s,Text& v) {if(!(s>>std::quoted(v)))throw RuleError("Corrupt data record.");}
template<class T> static void get(std::istream& s,T& v) {if(!(s>>v))throw RuleError("Corrupt data record.");}
template<class... T> static void read(std::istream& s,T&... vals) {(get(s,vals),...);}
static void putPermit(std::ostream& o,const Text& tag,const Permit& p,const GuestPermit* g=nullptr) {
    o<<tag;
    put(o,p.id);put(o,p.owner);put(o,p.plate);put(o,p.zone);put(o,p.semester);put(o,p.startDate);
    put(o,p.expiryDate);put(o,p.issueDate);put(o,p.fee);put(o,p.status);put(o,p.qr);
    put(o,p.comment);put(o,p.renewedFrom);put(o,p.reminderSent);
    if(g) { put(o,g->guestName);put(o,g->guestPhone);put(o,g->visitDate);put(o,g->hostDepartment); }
    o<<'\n';
}
static void readPermit(std::istream& s,Permit& p) {read(s,p.id,p.owner,p.plate,p.zone,p.semester,p.startDate,p.expiryDate,p.issueDate,p.fee,p.status,p.qr,p.comment,p.renewedFrom,p.reminderSent);}
static void putEvent(std::ostream& o,const Text& tag,const GateEvent& e) {
    line(o,tag,e.id,e.plate,e.zone,e.direction,e.method,e.state,e.confirmedAt,e.owner,e.manual,e.created,e.expires);
}
static GateEvent readEvent(std::istream& s) {GateEvent e;read(s,e.id,e.plate,e.zone,e.direction,e.method,e.state,e.confirmedAt,e.owner,e.manual,e.created,e.expires);return e;}
void Repository::saveFile(const fs::path& path,const State& d) {
    if(!path.parent_path().empty())fs::create_directories(path.parent_path());
    auto tmp=path;tmp+=".tmp";
    try {
        std::ofstream o(tmp,std::ios::binary|std::ios::trunc);if(!o)throw RuleError("Cannot open storage.");
        line(o,"CAMPUSPARK_V1",d.next,d.permitFee);
        for(const auto& [id,p]:d.users)line(o,"USER",id,p->role(),p->getFullName(),p->getEmail(),p->getPhone(),p->passwordRecord(),p->isActive(),p->isVerified(),p->getDepartment(),p->getStudyLevel());
        for(const auto& [k,v]:d.vehicles)line(o,"VEH",v.plate,v.make,v.model,v.color,v.year,v.owner);
        for(const auto& [k,p]:d.permits)putPermit(o,"PER",p);
        for(const auto& [k,p]:d.guests)putPermit(o,"GST",p,&p);
        for(const auto& [k,z]:d.zones)line(o,"ZONE",z.name,z.mode,z.capacity,z.occupied);
        for(const auto& [k,f]:d.fines)line(o,"FINE",f.id,f.plate,f.type,f.issuedAt,f.description,f.photoName,f.photoData,f.owner,f.amount,f.officer,f.status);
        for(const auto& [k,p]:d.payments)line(o,"PAY",p.id,p.purpose,p.target,p.transactionRef,p.status,p.paidAt,p.owner,p.amount);
        for(const auto& [k,a]:d.appeals)line(o,"APPEAL",a.id,a.fineId,a.reason,a.submittedAt,a.comment,a.responseAt,a.owner,a.status);
        for(const auto& n:d.notifications)line(o,"NOTICE",n.owner,n.message,n.at,n.channel);
        for(const auto& n:d.smsOutbox)line(o,"SMS",n.owner,n.message,n.at,n.channel);
        for(const auto& [p,z]:d.inside)line(o,"INSIDE",p,z);
        for(const auto& [k,e]:d.reservations)putEvent(o,"RES",e);
        for(const auto& e:d.manualQueue)putEvent(o,"MANUAL",e);
        for(const auto& e:d.gateEvents)putEvent(o,"GATE",e);
        for(const auto& a:d.denials)line(o,"DENIAL",a.zone,a.at,a.reason);
        o<<"END\n";o.flush();if(!o)throw RuleError("Storage write failed.");o.close();if(!o)throw RuleError("Storage close failed.");
#ifdef _WIN32
        if(!MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            throw RuleError("Atomic storage replacement failed.");
#else
        fs::rename(tmp,path);
#endif
    }catch(...){std::error_code ec;fs::remove(tmp,ec);throw;}
}
State Repository::loadFile(const fs::path& path) {
    std::ifstream in(path,std::ios::binary); if(!in)throw RuleError("Cannot read data file.");
    State d;Text tag,row;bool end=false;
    if(!std::getline(in,row))throw RuleError("Empty data file.");
    {std::istringstream s(row);s>>tag;if(tag!="CAMPUSPARK_V1")throw RuleError("Unsupported data version.");read(s,d.next,d.permitFee);}
    while(std::getline(in,row)){
        std::istringstream s(row);s>>tag;
        if(tag=="END"){end=true;break;}
        if(tag=="USER"){int id;bool active,verified;Text role,n,e,p,h,dep,l;read(s,id,role,n,e,p,h,active,verified,dep,l);d.users[id]=createPerson(role,id,n,e,p,h,active,verified,dep,l);}
        else if(tag=="VEH"){Vehicle v;read(s,v.plate,v.make,v.model,v.color,v.year,v.owner);d.vehicles[v.plate]=v;}
        else if(tag=="PER"){Permit p;readPermit(s,p);d.permits[p.id]=p;}
        else if(tag=="GST"){GuestPermit g;readPermit(s,g);read(s,g.guestName,g.guestPhone,g.visitDate,g.hostDepartment);d.guests[g.id]=g;}
        else if(tag=="ZONE"){ParkingZone z;read(s,z.name,z.mode,z.capacity,z.occupied);d.zones[z.name]=z;}
        else if(tag=="FINE"){Fine f;read(s,f.id,f.plate,f.type,f.issuedAt,f.description,f.photoName,f.photoData,f.owner,f.amount,f.officer,f.status);d.fines[f.id]=f;}
        else if(tag=="PAY"){Payment p;read(s,p.id,p.purpose,p.target,p.transactionRef,p.status,p.paidAt,p.owner,p.amount);d.payments[p.id]=p;}
        else if(tag=="APPEAL"){Appeal a;read(s,a.id,a.fineId,a.reason,a.submittedAt,a.comment,a.responseAt,a.owner,a.status);d.appeals[a.id]=a;}
        else if(tag=="NOTICE"||tag=="SMS"){Notification n;read(s,n.owner,n.message,n.at,n.channel);(tag=="NOTICE"?d.notifications:d.smsOutbox).push_back(n);}
        else if(tag=="INSIDE"){Text p,z;read(s,p,z);d.inside[p]=z;}
        else if(tag=="RES"){auto e=readEvent(s);d.reservations[e.id]=e;}
        else if(tag=="MANUAL")d.manualQueue.push_back(readEvent(s));
        else if(tag=="GATE")d.gateEvents.push_back(readEvent(s));
        else if(tag=="DENIAL"){Denial a;read(s,a.zone,a.at,a.reason);d.denials.push_back(a);}
        else throw RuleError("Unknown data record.");
        if(s>>std::ws && !s.eof())throw RuleError("Unexpected data in record.");
    }
    if(!end||d.users.empty()||d.next<1)throw RuleError("Incomplete data file.");
    for(const auto& [k,z]:d.zones)if(z.capacity<1||z.occupied<0||z.occupied>z.capacity)throw RuleError("Invalid zone data.");
    return d;
}
Repository::Repository(fs::path path,const State* initial):path_(std::move(path)) {
    if(fs::exists(path_))data_=loadFile(path_);
    else {data_=initial?initial->deepCopy():demoState();saveFile(path_,data_);}
}
State Repository::snapshot() const {std::lock_guard<std::mutex> lock(mutex_);return data_.deepCopy();}
void Repository::backup(const fs::path& to) const {std::lock_guard<std::mutex> lock(mutex_);saveFile(to,data_);}
void Repository::restore(const fs::path& from) {
    std::lock_guard<std::mutex> lock(mutex_);State copy=loadFile(from);saveFile(path_,copy);data_=std::move(copy);
}
}

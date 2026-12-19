#include "Models.h"
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <cctype>
#include <utility>

namespace campus {
Person::Person(int id, Text name, Text email, Text phone, Text hash, bool active,
               bool verified, Text department, Text level)
    : id_(id), name_(std::move(name)), email_(std::move(email)), phone_(std::move(phone)),
      passwordHash_(std::move(hash)), active_(active), verified_(verified),
      department_(std::move(department)), studyLevel_(std::move(level)) {}
bool Person::checkPassword(const Text& password) const { return verifyPassword(password,passwordHash_); }
void Person::changePassword(const Text& password) {
    if(password.size()<8 || password.size()>128) throw RuleError("Password must contain 8 to 128 characters.");
    passwordHash_=hashPassword(password);
}
std::set<Text> Driver::permissions() const { return {"dashboard","vehicles","permits","fines","notifications"}; }
void Driver::registerVehicle(int owned) const {
    if(owned>=maxVehicle) throw RuleError("Maximum limit of 2 vehicles per user reached.");
}
std::set<Text> FacultyStaff::permissions() const { auto p=Driver::permissions();p.insert("guests");return p; }
std::set<Text> SecurityOfficer::permissions() const { return {"dashboard","gate","guests","enforcement"}; }
std::set<Text> ParkingAdmin::permissions() const { return {"dashboard","review","zones","reports"}; }
std::set<Text> SystemAdmin::permissions() const { return {"dashboard","users","backups"}; }

std::shared_ptr<Person> createPerson(const Text& r,int id,const Text& n,const Text& e,const Text& p,
        const Text& h,bool a,bool v,const Text& d,const Text& l) {
    if(r=="Student") return std::make_shared<Student>(id,n,e,p,h,a,v,d,l);
    if(r=="FacultyStaff") return std::make_shared<FacultyStaff>(id,n,e,p,h,a,v,d,l);
    if(r=="SecurityOfficer") return std::make_shared<SecurityOfficer>(id,n,e,p,h,a,v,d,l);
    if(r=="ParkingAdmin") return std::make_shared<ParkingAdmin>(id,n,e,p,h,a,v,d,l);
    if(r=="SystemAdmin") return std::make_shared<SystemAdmin>(id,n,e,p,h,a,v,d,l);
    if(r=="UniversityManagement") return std::make_shared<UniversityManagement>(id,n,e,p,h,a,v,d,l);
    throw RuleError("Invalid role.");
}
void Vehicle::updateVehicleInfo(const Text& p,const Text& m,const Text& mo,const Text& c,int y) {
    plate=p;make=m;model=mo;color=c;year=y;
}
bool Permit::isExpired(Time now) const { return dateOf(now)>expiryDate; }
bool Permit::isActive(Time now) const { return status=="Active" && dateOf(now)>=startDate && !isExpired(now); }
void Permit::approve() {
    if(status!="Pending") throw RuleError("Only Pending requests can be reviewed.");
    status="Awaiting Payment";
}
void Permit::reject(const Text& reason) {
    if(status!="Pending") throw RuleError("Only Pending requests can be reviewed.");
    status="Rejected";comment=reason;
}
void Permit::activate(Time now,const Text& credential) {
    if(status!="Awaiting Payment" || isExpired(now)) throw RuleError("Permit not awaiting valid payment.");
    status="Active";qr=credential;
}
void Permit::suspend() { if(status=="Active") status="Suspended"; }
void Permit::restore(Time now) { if(status=="Suspended" && !isExpired(now)) status="Active"; }
void Permit::cancel() {
    if(status!="Pending" && status!="Awaiting Payment") throw RuleError("Only pending or awaiting payment requests can be cancelled.");
    status="Cancelled";
}
bool GuestPermit::isExpired(Time now) const { return timestamp(now)>=visitDate+"T23:59:00"; }
bool GuestPermit::isActive(Time now) const { return status=="Active" && dateOf(now)==visitDate && !isExpired(now); }
void GuestPermit::expireAtEndOfDay(Time now) { if(isExpired(now)) status="Expired"; }
void ParkingZone::recordEntry() { if(occupied>=capacity) throw RuleError("Zone is Full.");++occupied; }
void ParkingZone::recordExit() { if(occupied<=0) throw RuleError("No occupied spaces to release.");--occupied; }
void Fine::markAsPaid() { if(status!="Unpaid") throw RuleError("Only unpaid fines can be paid.");status="Paid"; }
void Fine::markAsAppealed() { if(status!="Unpaid") throw RuleError("Only unpaid fines can be appealed.");status="Under Appeal"; }
void Fine::cancelFine() { if(status!="Unpaid"&&status!="Under Appeal") throw RuleError("Fine cannot be cancelled.");status="Cancelled"; }
void Appeal::resolve(bool yes,const Text& why,Time now) {
    if(status!="Pending") throw RuleError("Appeal already resolved.");
    status=yes?"Accepted":"Rejected";comment=why;responseAt=timestamp(now);
}
static std::tm local(Time t) {
    std::tm out{};
#ifdef _WIN32
    localtime_s(&out,&t);
#else
    localtime_r(&t,&out);
#endif
    return out;
}
Text timestamp(Time t) { auto tm=local(t);std::ostringstream os;os<<std::put_time(&tm,"%Y-%m-%dT%H:%M:%S");return os.str(); }
Text dateOf(Time t) { return timestamp(t).substr(0,10); }
Time systemNow() { return std::time(nullptr); }
Time parseTime(const Text& input) {
    Text s=input;
    if(s.size()==10) s+="T00:00:00";
    if(s.size()==16) s+=":00";
    if(s.size()!=19 || s[10]!='T') throw RuleError("Invalid date/time (YYYY-MM-DDTHH:MM).");
    std::tm t{};std::istringstream is(s);is>>std::get_time(&t,"%Y-%m-%dT%H:%M:%S");
    if(is.fail() || !is.eof()) { // get_time may leave eofbit unset after consuming all input
        if(is.fail() || is.peek()!=std::char_traits<char>::eof()) throw RuleError("Invalid date/time.");
    }
    t.tm_isdst=-1; auto output=std::mktime(&t);
    if(output==static_cast<Time>(-1)||timestamp(output)!=s) throw RuleError("Invalid date/time.");
    return output;
}
long long daysBetween(const Text& a,const Text& b) {
    // Noon reduces DST boundary effects; round to calendar days.
    double d=std::difftime(parseTime(b.substr(0,10)+"T12:00:00"),parseTime(a.substr(0,10)+"T12:00:00"))/86400.0;
    return static_cast<long long>(d>=0?d+0.5:d-0.5);
}
std::vector<Semester> semesters(Time now) {
    auto t=local(now);int y=t.tm_year+1900;
    auto fall=[](int n){auto yr=std::to_string(n);return Semester{"Fall "+yr,yr+"-09-01",std::to_string(n+1)+"-01-31"};};
    auto spring=[](int n){auto yr=std::to_string(n);return Semester{"Spring "+yr,yr+"-02-01",yr+"-08-31"};};
    if(t.tm_mon==0) return {fall(y-1),spring(y)};
    if(t.tm_mon<8) return {spring(y),fall(y)};
    return {fall(y),spring(y+1)};
}
Text required(Text value,const Text& label) {
    auto space=[](unsigned char c){return std::isspace(c)!=0;};
    auto first=std::find_if_not(value.begin(),value.end(),space);
    auto last=std::find_if_not(value.rbegin(),value.rend(),space).base();
    if(first>=last) throw RuleError(label+" is required.");
    value=Text(first,last);
    if(value.size()>500 || std::any_of(value.begin(),value.end(),[](unsigned char c){return c<32||c==127;}))
        throw RuleError(label+" contains invalid characters or is too long.");
    return value;
}
Text normalizePlate(Text s) {
    s=required(s,"Plate");
    s.erase(std::remove_if(s.begin(),s.end(),[](unsigned char c){return c==' ';}),s.end());
    std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return static_cast<char>(std::toupper(c));});
    if(s.size()>32) throw RuleError("Plate is too long.");
    return s;
}
Text lower(Text s) { std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});return s; }
bool liveStatus(const Text& s) { return s=="Pending"||s=="Awaiting Payment"||s=="Active"||s=="Suspended"; }
}

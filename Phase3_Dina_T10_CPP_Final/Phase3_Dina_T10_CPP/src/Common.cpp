#include "Services.h"
#include <algorithm>
#include <climits>
namespace campus {
const Person& actor(const State& d,int uid,const char* perm) {
    auto it=d.users.find(uid);
    if(it==d.users.end()||!it->second->isActive())throw RuleError("Please sign in with an active account.");
    if(*perm!=0&&!it->second->can(perm))throw RuleError("Access denied for this role.");
    return *it->second;
}
Text nextId(State& d,const Text& prefix) {if(d.next==INT_MAX)throw RuleError("ID limit reached.");return prefix+"-"+std::to_string(d.next++);}
void notify(State& d,int uid,const Text& msg,Time now) {d.notifications.push_back({uid,msg,timestamp(now),"In-app"});}
std::pair<int,int> unpaidBalance(const State& d,int uid) {
    int n=0,total=0;for(const auto& [k,f]:d.fines)if(f.owner==uid&&(f.status=="Unpaid"||f.status=="Under Appeal")){++n;total+=f.amount;}return {n,total};
}
void updateSuspension(State& d,int uid,Time now) {
    if(uid==0)return;
    auto [n,total]=unpaidBalance(d,uid);
    for(auto& [k,p]:d.permits)if(p.owner==uid) {
        if(p.isExpired(now)&&liveStatus(p.status))p.status="Expired";
        auto before=p.status;
        if(n>=3||total>=1000)p.suspend();else p.restore(now);
        if(before!=p.status)notify(d,uid,"Permit "+p.id+": "+p.status+". Unpaid balance: "+std::to_string(total)+" EGP.",now);
    }
}
bool refresh(State& d,Time now) {
    bool changed=false;
    for(auto& [k,p]:d.permits){
        if(liveStatus(p.status)&&p.isExpired(now)){p.status="Expired";notify(d,p.owner,"Permit "+p.id+" expired.",now);changed=true;}
        else if((p.status=="Active"||p.status=="Suspended")&&!p.reminderSent&&daysBetween(dateOf(now),p.expiryDate)<=7){
            p.reminderSent=true;notify(d,p.owner,"Permit "+p.id+" expires on "+p.expiryDate+".",now);changed=true;
        }
    }
    for(auto& [k,p]:d.guests)if(p.status!="Expired"&&p.isExpired(now)){p.expireAtEndOfDay(now);changed=true;}
    for(auto& [k,e]:d.reservations)if(e.state=="Reserved"&&now>=e.expires){e.state="Abandoned";changed=true;}
    return changed;
}
std::map<Text,Text> presentPlates(const State& d) {
    auto result=d.inside;
    for(const auto& e:d.manualQueue){if(e.direction=="entry")result[e.plate]=e.zone;else result.erase(e.plate);}return result;
}
int effectiveOccupancy(const State& d,const Text& z) {
    int n=get(d.zones,z,"zone").occupied;for(const auto& e:d.manualQueue)if(e.zone==z)n+=e.direction=="entry"?1:-1;return n;
}
int reservedCount(const State& d,const Text& z) {
    int n=0;for(const auto& [k,e]:d.reservations)if(e.zone==z&&e.direction=="entry"&&e.state=="Reserved")++n;return n;
}
int fineRate(const Text& type) {
    if(type=="Wrong Zone")return 250;
    if(type=="Expired Permit")return 350;
    if(type=="Restricted/Emergency Lane")return 500;
    throw RuleError("Invalid violation type.");
}
int integer(const Text& v,const Text& label) {
    try {size_t n=0;int x=std::stoi(v,&n);if(n!=v.size())throw std::invalid_argument("integer");return x;}catch(...){throw RuleError(label+" must be an integer.");}
}
std::pair<Text,Text> MockPayment::charge(int,bool ok) const {return {ok?"Success":"Failed","TX-"+randomHex(8)};}
Payment recordPayment(State& d,const PaymentGateway& gateway,int owner,int amount,const Text& purpose,const Text& target,bool success,Time now) {
    auto [status,ref]=gateway.charge(amount,success);
    Payment p{nextId(d,"PAY"),purpose,target,ref,status,timestamp(now),owner,amount};d.payments[p.id]=p;return p;
}
static const Text alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
Text encodeBase64(const std::vector<unsigned char>& data) {
    Text r;r.reserve((data.size()+2)/3*4);
    for(size_t i=0;i<data.size();i+=3){unsigned n=static_cast<unsigned>(data[i])<<16;
      bool b=i+1<data.size(),c=i+2<data.size();if(b)n|=static_cast<unsigned>(data[i+1])<<8;if(c)n|=data[i+2];
      r+=alphabet[(n>>18)&63];r+=alphabet[(n>>12)&63];r+=b?alphabet[(n>>6)&63]:'=';r+=c?alphabet[n&63]:'=';}
    return r;
}
std::vector<unsigned char> decodeBase64(const Text& s) {
    if(s.size()%4)throw RuleError("Invalid base64 data.");
    std::vector<unsigned char> result;result.reserve(s.size()/4*3);
    for(size_t i=0;i<s.size();i+=4){
        int v[4]{};int pad=0;
        for(int j=0;j<4;++j){char c=s[i+j];if(c=='='){if(j<2||i+4!=s.size())throw RuleError("Invalid base64 padding.");++pad;v[j]=0;}else{if(pad)throw RuleError("Invalid base64 padding.");auto p=alphabet.find(c);if(p==Text::npos)throw RuleError("Invalid base64 data.");v[j]=static_cast<int>(p);}}
        unsigned n=(v[0]<<18)|(v[1]<<12)|(v[2]<<6)|v[3];result.push_back(static_cast<unsigned char>(n>>16));
        if(pad<2)result.push_back(static_cast<unsigned char>(n>>8));
        if(!pad)result.push_back(static_cast<unsigned char>(n));
    }return result;
}
Application::Application(fs::path path,Clock c,const State* initial,const SISGateway* sis,const PaymentGateway* payment)
    :repo(std::move(path),initial),clock(std::move(c)),
     accounts(repo,clock,sis?*sis:defaultSis),permits(repo,clock,sis?*sis:defaultSis,payment?*payment:defaultPayment),
     gate(repo,clock),enforcement(repo,clock,payment?*payment:defaultPayment),admin(repo,clock){}
State Application::snapshot(){repo.maintain([&](State& d){return refresh(d,clock());});return repo.snapshot();}
void Application::tick(){snapshot();admin.dailyBackup();}
}

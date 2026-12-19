#include "Services.h"
#include <algorithm>
#include <cstdint>
namespace campus {
static std::uint32_t readU32(const std::vector<unsigned char>& b,std::size_t i) {
    return (std::uint32_t(b[i])<<24)|(std::uint32_t(b[i+1])<<16)|(std::uint32_t(b[i+2])<<8)|b[i+3];
}
static std::uint32_t crc32(const std::vector<unsigned char>& b,std::size_t begin,std::size_t end) {
    std::uint32_t crc=0xffffffffU;
    for(std::size_t i=begin;i<end;++i){crc^=b[i];for(int bit=0;bit<8;++bit)crc=(crc>>1)^((crc&1)?0xedb88320U:0);}
    return ~crc;
}
// Structural validation (not a full image decoder). Prevent malformed PNG chunks.
static void validatePNG(const std::vector<unsigned char>& bytes) {
    std::size_t i=8;bool header=false,data=false,ended=false;
    while(i+12<=bytes.size()){
        auto length=readU32(bytes,i);
        if(length>bytes.size()-i-12)throw RuleError("Invalid PNG chunk length.");
        Text type(bytes.begin()+static_cast<std::ptrdiff_t>(i+4),bytes.begin()+static_cast<std::ptrdiff_t>(i+8));
        if(crc32(bytes,i+4,i+8+length)!=readU32(bytes,i+8+length))throw RuleError("Invalid PNG checksum.");
        if(!header){
            if(type!="IHDR"||length!=13)throw RuleError("Invalid PNG header.");
            auto w=readU32(bytes,i+8),h=readU32(bytes,i+12);
            if(!w||!h||std::uint64_t(w)*h>16000000)throw RuleError("PNG dimensions exceed limit.");
            header=true;
        }
        if(type=="IDAT")data=true;
        i+=12+length;
        if(type=="IEND"){ended=length==0;break;}
    }
    if(!header||!data||!ended||i!=bytes.size())throw RuleError("Incomplete PNG photo.");
}
static Text validatePhoto(const Text& data) {
    constexpr std::size_t maxBytes=1048576;
    if(data.empty()||data.size()>1450000)throw RuleError("Photo evidence is required (maximum 1 MB).");
    const Text png="data:image/png;base64,",jpg="data:image/jpeg;base64,";
    bool isPng=data.rfind(png,0)==0; bool isJpg=data.rfind(jpg,0)==0;
    if(!isPng&&!isJpg)throw RuleError("Upload PNG or JPEG photo.");
    auto bytes=decodeBase64(data.substr(isPng?png.size():jpg.size()));
    if(bytes.size()>maxBytes)throw RuleError("Photo must be under 1 MB.");
    const std::vector<unsigned char> p={137,80,78,71,13,10,26,10};
    const std::vector<unsigned char> j={255,216,255};
    const auto& sig=isPng?p:j;
    if(bytes.size()<sig.size()+10||!std::equal(sig.begin(),sig.end(),bytes.begin()))throw RuleError("Invalid image signature.");
    if(isPng)validatePNG(bytes);
    else if(bytes[bytes.size()-2]!=255||bytes.back()!=217)throw RuleError("Incomplete JPEG photo.");
    return isPng?"evidence.png":"evidence.jpg";
}
std::map<Text,Text> EnforcementService::lookup(int uid,Text plate) {
    auto now=clock();repo.maintain([&](State& d){return refresh(d,now);});auto d=repo.snapshot();actor(d,uid,"enforcement");plate=normalizePlate(plate);
    auto it=d.vehicles.find(plate);if(it==d.vehicles.end())return {{"Plate",plate},{"Owner","Unregistered"},{"Permit","None"}};
    const Permit* best=nullptr;for(const auto& [id,p]:d.permits)if(p.owner==it->second.owner&&(!best||std::make_pair(p.isActive(now),p.issueDate)>std::make_pair(best->isActive(now),best->issueDate)))best=&p;
    return {{"Plate",plate},{"Owner",d.users.at(it->second.owner)->getFullName()},{"Permit",best?best->status:"None"},{"Zone",best?best->zone:"-"}};
}
Fine EnforcementService::recordViolation(int uid,Text plate,Text type,Text when,Text description,const Text& photo) {
    auto now=clock();return repo.write([&](State& d){
        actor(d,uid,"enforcement");refresh(d,now);plate=normalizePlate(plate);int rate=fineRate(type);
        auto t=parseTime(when);if(t>now)throw RuleError("Violation timestamp cannot be in the future.");
        description=required(description,"Description");auto photoName=validatePhoto(photo);
        int owner=d.vehicles.count(plate)?d.vehicles.at(plate).owner:0;
        Fine f;f.id=nextId(d,"FINE");f.plate=plate;f.type=type;f.issuedAt=timestamp(t);f.description=description;
        f.photoName=photoName;f.photoData=photo;f.owner=owner;f.amount=owner?rate:0;f.officer=uid;d.fines[f.id]=f;
        if(owner){notify(d,owner,"Fine "+f.id+": "+type+", "+std::to_string(f.amount)+" EGP.",now);updateSuspension(d,owner,now);}
        return f;
    });
}
Payment EnforcementService::pay(int uid,const Text& id,bool success) {
    auto now=clock();return repo.write([&](State& d){
        actor(d,uid,"fines");auto& f=get(d.fines,id,"fine");
        if(f.owner!=uid||f.status!="Unpaid")throw RuleError("Only your unpaid fines can be paid.");
        auto p=recordPayment(d,gateway,uid,f.amount,"Fine",id,success,now);
        if(p.isSuccessful()){f.markAsPaid();notify(d,uid,"Fine "+id+" paid.",now);updateSuspension(d,uid,now);}return p;
    });
}
Appeal EnforcementService::appeal(int uid,const Text& id,Text reason){
    auto now=clock();return repo.write([&](State& d){
        actor(d,uid,"fines");auto& f=get(d.fines,id,"fine");if(f.owner!=uid)throw RuleError("Access denied: not your fine.");
        if(daysBetween(f.issuedAt,dateOf(now))>14)throw RuleError("Appeal deadline exceeded (14 days).");
        for(const auto& [k,a]:d.appeals)if(a.fineId==id)throw RuleError("Fine has already been appealed.");
        reason=required(reason,"Appeal reason");f.markAsAppealed();
        Appeal a;a.id=nextId(d,"APP");a.fineId=id;a.owner=uid;a.reason=reason;a.submittedAt=timestamp(now);d.appeals[a.id]=a;return a;
    });
}
Appeal EnforcementService::reviewAppeal(int uid,const Text& id,bool accept,Text comment) {
    auto now=clock();return repo.write([&](State& d){
        actor(d,uid,"review");auto& a=get(d.appeals,id,"appeal");auto& f=get(d.fines,a.fineId,"fine");
        if(f.status!="Under Appeal")throw RuleError("Fine is not under appeal.");
        a.resolve(accept,required(comment,"Admin comment"),now);if(accept)f.cancelFine();else f.status="Unpaid";
        notify(d,f.owner,"Appeal "+id+": "+a.status+". "+a.comment,now);updateSuspension(d,f.owner,now);return a;
    });
}
void EnforcementService::cancelFine(int uid,const Text& id,Text reason) {
    auto now=clock();repo.write([&](State& d){
        actor(d,uid,"review");auto& f=get(d.fines,id,"fine");reason=required(reason,"Cancellation reason");f.cancelFine();
        for(auto& [k,a]:d.appeals)if(a.fineId==id&&a.status=="Pending")a.resolve(true,reason,now);
        if(f.owner){notify(d,f.owner,"Fine "+id+" cancelled: "+reason,now);updateSuspension(d,f.owner,now);}
    });
}
}

#include "Services.h"
namespace campus {
Permit PermitService::apply(int uid,Text plate,const Text& semester,const Text& renewal) {
    auto now=clock();
    return repo.write([&](State& d){
        refresh(d,now);
        const auto& person=actor(d,uid,"permits");const auto& driver=dynamic_cast<const Driver&>(person);
        if(!sis.verify(person))throw RuleError("SIS could not verify university status.");
        if(!renewal.empty()){
            const auto& old=get(d.permits,renewal,"permit");
            if(old.owner!=uid)throw RuleError("Access denied: not your permit.");
            if(old.status!="Active"&&old.status!="Suspended"&&old.status!="Expired")throw RuleError("Only issued permits can be renewed.");
            if(old.semester==semester)throw RuleError("Select a different semester for renewal.");
            plate=old.plate;
        }
        auto& v=get(d.vehicles,normalizePlate(plate),"vehicle");if(v.owner!=uid)throw RuleError("Select your own registered vehicle.");
        Semester selected;for(const auto& option:semesters(now))if(option.name==semester)selected=option;
        if(selected.name.empty())throw RuleError("Select current or next semester.");
        for(const auto& [id,p]:d.permits)if(p.owner==uid&&p.semester==semester&&liveStatus(p.status))
            throw RuleError("Only one active permit/request per semester is permitted.");
        Text zone=driver.getAllowedZone();
        auto& z=get(d.zones,zone,"assigned zone");if(z.mode=="Closed")throw RuleError("Assigned zone is closed.");
        if(zone=="B"){
            int allocated=0;for(const auto& [id,p]:d.permits)if(p.zone=="B"&&p.semester==semester&&liveStatus(p.status))++allocated;
            if(allocated>=z.capacity)throw RuleError("Zone B permit capacity is full.");
        }
        Permit p;p.id=nextId(d,"PER");p.owner=uid;p.plate=v.plate;p.zone=zone;p.semester=semester;
        p.startDate=selected.start;p.expiryDate=selected.end;p.issueDate=timestamp(now);p.fee=d.permitFee;p.renewedFrom=renewal;
        d.permits[p.id]=p;return p;
    });
}
Permit PermitService::review(int uid,const Text& id,bool yes,Text comment) {
    auto now=clock();return repo.write([&](State& d){
        actor(d,uid,"review");refresh(d,now);auto& p=get(d.permits,id,"permit");
        if(yes){p.approve();p.comment=comment.empty()?"":required(comment,"Comment");notify(d,p.owner,"Permit "+id+" approved; awaiting payment.",now);}
        else{p.reject(required(comment,"Rejection reason"));notify(d,p.owner,"Permit "+id+" rejected: "+p.comment,now);}
        return p;
    });
}
Payment PermitService::pay(int uid,const Text& id,bool success) {
    auto now=clock();return repo.write([&](State& d){
        actor(d,uid,"permits");refresh(d,now);auto& p=get(d.permits,id,"permit");
        if(p.owner!=uid||p.status!="Awaiting Payment")throw RuleError("Only your approved, awaiting-payment permit can be paid.");
        auto payment=recordPayment(d,gateway,uid,p.fee,"PermitFee",id,success,now);
        if(payment.isSuccessful()){p.activate(now,"QR-"+randomHex(8));notify(d,uid,"Digital permit "+id+" issued for Zone "+p.zone+".",now);updateSuspension(d,uid,now);}
        return payment;
    });
}
void PermitService::cancel(int uid,const Text& id) {
    repo.write([&](State& d){actor(d,uid,"permits");refresh(d,clock());auto& p=get(d.permits,id,"permit");if(p.owner!=uid)throw RuleError("Not your permit.");p.cancel();});
}
GuestPermit PermitService::issueGuest(int uid,Text name,Text phone,Text plate,Text visit,Text department) {
    auto now=clock();return repo.write([&](State& d){
        actor(d,uid,"guests");refresh(d,now);
        name=required(name,"Guest name");phone=required(phone,"Phone");plate=normalizePlate(plate);department=required(department,"Host department");
        if(visit.size()!=10)throw RuleError("Enter a valid visit date.");
        parseTime(visit);
        if(timestamp(now)>=visit+"T23:59:00")throw RuleError("Visit date is in the past or already expired.");
        if(!d.zones.count("V")||d.zones.at("V").mode=="Closed")throw RuleError("Visitor Zone V is unavailable.");
        if(d.vehicles.count(plate))throw RuleError("Registered campus vehicles must use their regular permit.");
        for(const auto& [id,g]:d.guests)if(g.plate==plate&&g.visitDate==visit)return g;
        GuestPermit g;g.id=nextId(d,"GST");g.owner=uid;g.plate=plate;g.zone="V";g.semester="Guest";
        g.startDate=visit;g.expiryDate=visit;g.issueDate=timestamp(now);g.status="Active";g.qr="QR-"+randomHex(8);
        g.guestName=name;g.guestPhone=phone;g.visitDate=visit;g.hostDepartment=department;
        d.guests[g.id]=g;notify(d,uid,"Guest pass "+g.id+" issued; SMS queued (simulation).",now);
        d.smsOutbox.push_back({uid,"To "+phone+": "+g.id+" / "+g.qr+" / "+plate+" / "+visit,timestamp(now),"SMS simulated"});
        return g;
    });
}
}

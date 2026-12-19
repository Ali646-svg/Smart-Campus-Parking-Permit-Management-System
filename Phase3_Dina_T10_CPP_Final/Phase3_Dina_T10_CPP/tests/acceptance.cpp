#include "Http.h"
#include "QR.h"
#include <iostream>
#include <fstream>
#include <chrono>
#include <future>
#include <functional>
#include <algorithm>

using namespace campus;
using namespace std::chrono;
static void check(bool b,const Text& why){if(!b)throw std::runtime_error(why);}
template<class F> static void denied(F f,const Text& part=""){
    try{f();}catch(const RuleError& e){check(part.empty()||Text(e.what()).find(part)!=Text::npos,"Unexpected error: "+Text(e.what()));return;}
    throw std::runtime_error("Expected operation to fail");
}
static bool has(const Text& text,const Text& part){return text.find(part)!=Text::npos;}
static const Text photo="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAIAAACQkWg2AAAAGUlEQVR4nGNM6VnAQApgIkn1qIZRDUNKAwD58AGwiMtdawAAAABJRU5ErkJggg==";
struct Fixture{
    fs::path root;Time now=parseTime("2026-12-15T12:00:00");Application app;
    static fs::path folder(){return fs::temp_directory_path()/("campuspark-cpp-test-"+randomHex(8));}
    explicit Fixture(const State& seed):root(folder()),app(root/"parking.txt",[this]{return now;},&seed){}
    ~Fixture(){std::error_code ec;fs::remove_all(root,ec);}
    Vehicle reg(int user,const Text& plate){return app.accounts.registerVehicle(user,plate,"Toyota","Corolla","White",2022);}
    Permit permit(int uid,const Text& plate){reg(uid,plate);auto p=app.permits.apply(uid,plate,semesters(now)[0].name);app.permits.review(4,p.id,true);check(app.permits.pay(uid,p.id,true).isSuccessful(),"payment");return app.snapshot().permits.at(p.id);}
    GuestPermit guest(const Text& plate="GST-4040"){return app.permits.issueGuest(2,"Omar Khaled","01012345678",plate,dateOf(now),"Computer Science");}
    Fine fine(const Text& plate,const Text& type="Wrong Zone"){return app.enforcement.recordViolation(3,plate,type,timestamp(now),"Photo evidence",photo);}
    GateDecision scan(const Text& zone,const Text& direction,const Text& method,const Text& token,bool allowed=true,bool manual=false){
        auto start=steady_clock::now();auto r=app.gate.scan(3,zone,direction,method,token,manual);
        check(steady_clock::now()-start<seconds(2),"Gate response exceeded 2 s.");check(r.opened==allowed,"Unexpected gate decision: "+r.reason);return r;
    }
    Text passage(const Text& zone,const Text& direction,const Text& method,const Text& token,bool manual=false){
        auto r=scan(zone,direction,method,token,true,manual);app.gate.confirm(3,r.reservation);return r.reservation;
    }
    ZoneInfo zone(const Text& z){for(auto info:app.gate.dashboard())if(info.zone==z)return info;throw std::runtime_error("zone missing");}
    void baseline(const Text& z,int occupied){app.repo.write([&](State& d){d.zones.at(z).occupied=occupied;});}
    State state(){return app.snapshot();}
};
int main(int argc,char** argv){
    Text selected;
    if(argc==3&&Text(argv[1])=="--case")selected=argv[2];
    else if(argc!=1){std::cerr<<"Usage: acceptance_tests [--case AT-01|REG-01]\n";return 2;}
    State seed=demoState();int pass=0,fail=0;
    auto test=[&](const Text& name,const std::function<void(Fixture&)>& f){
        if(!selected.empty()&&name.substr(0,name.find(' '))!=selected)return;
        try{Fixture x(seed);f(x);std::cout<<"PASS "<<name<<'\n';++pass;}catch(const std::exception& e){std::cout<<"FAIL "<<name<<": "<<e.what()<<'\n';++fail;}
    };
    test("AT-01 two vehicles",[](Fixture& x){
        check(x.app.accounts.login("student@campus.demo","Campus123!")==1,"login");
        x.reg(1,"ABC-1234");x.app.accounts.registerVehicle(1,"XYZ-5678","Hyundai","Elantra","Black",2021);
        auto d=x.state();check(d.vehicles.size()==2&&d.vehicles.at("XYZ-5678").owner==1,"ownership");
    });
    test("AT-02 missing, duplicate, third",[](Fixture& x){
        x.reg(1,"ABC-1234");x.reg(1,"XYZ-5678");
        denied([&]{x.app.accounts.registerVehicle(7,"MISSING","Toyota","","White",2022);},"Model is required");
        denied([&]{x.reg(7,"abc-1234");},"already registered");denied([&]{x.reg(1,"LMN9012");},"Maximum limit");
        check(x.state().vehicles.size()==2,"invalid record stored");
    });
    test("AT-03 role-based permits and payment",[](Fixture& x){
        auto f=x.permit(2,"FAC-1"),s=x.permit(1,"STU-1");
        check(f.zone=="A"&&s.zone=="B"&&f.id!=s.id&&f.qr!=s.qr,"zone or IDs");
        check(f.status=="Active"&&s.status=="Active"&&f.expiryDate=="2027-01-31","permit expiry");
        check(x.state().payments.size()==2&&x.state().notifications.size()>=4,"payment/notifications");
        check(has(qrDataURI(f.qr),"data:image/bmp;base64,"),"QR image generated");
    });
    test("AT-04 duplicate and renewal",[](Fixture& x){
        auto p=x.permit(1,"ONE");x.reg(1,"TWO");denied([&]{x.app.permits.apply(1,"TWO","Fall 2026");},"one active permit");
        auto old=x.permit(7,"OLD");x.now=parseTime("2027-02-01T09:00:00");
        check(x.state().permits.at(old.id).status=="Expired","expiry");
        auto renewed=x.app.permits.apply(7,"","Spring 2027",old.id);x.app.permits.review(4,renewed.id,true);x.app.permits.pay(7,renewed.id,true);
        auto r=x.state().permits.at(renewed.id);check(r.status=="Active"&&r.expiryDate=="2027-08-31","renewal");
    });
    test("AT-05 entry and exit counts",[](Fixture& x){
        x.permit(1,"ONE");x.baseline("B",150);
        auto start=steady_clock::now();x.passage("B","entry","Plate","ONE");auto z=x.zone("B");
        check(z.occupied==151&&z.free==49&&steady_clock::now()-start<seconds(5),"entry");
        start=steady_clock::now();x.passage("B","exit","Plate","ONE");z=x.zone("B");
        check(z.occupied==150&&z.free==50&&steady_clock::now()-start<seconds(5),"exit");
    });
    test("AT-06 full and nearest zone",[](Fixture& x){
        x.permit(1,"ONE");x.baseline("B",199);auto start=steady_clock::now();x.passage("B","entry","Plate","ONE");
        auto z=x.zone("B");check(z.status=="Full"&&z.occupied==200&&z.free==0&&z.nearest=="A"&&steady_clock::now()-start<seconds(5),"full");
    });
    test("AT-07 guest Zone V",[](Fixture& x){
        auto g=x.guest();check(g.status=="Active"&&g.zone=="V"&&g.visitDate=="2026-12-15"&&x.state().smsOutbox.size()==1,"guest details");
        check(has(x.scan("A","entry","QR",g.qr,false).reason,"Wrong Zone"),"wrong zone");x.passage("V","entry","QR",g.qr);check(x.zone("V").occupied==1,"guest entry");
    });
    test("AT-08 guest exact expiry",[](Fixture& x){
        x.now=parseTime("2026-12-15T23:58:00");auto g=x.guest();x.scan("V","entry","QR",g.qr);
        x.now=parseTime("2026-12-15T23:59:00");check(x.state().guests.at(g.id).status=="Expired","expiry");
        check(has(x.scan("V","entry","QR",g.qr,false).reason,"Expired Guest Pass"),"expiry denial");
    });
    test("AT-09 lookup, evidence and 3 fixed fines",[](Fixture& x){
        x.permit(1,"WRONG");x.permit(2,"EXP");x.permit(7,"LANE");x.now=parseTime("2027-02-01T09:00:00");
        auto look=x.app.enforcement.lookup(3,"EXP");check(look.at("Permit")=="Expired"&&look.at("Owner")=="Dr. Karim Hassan","lookup");
        auto a=x.fine("WRONG"),b=x.fine("EXP","Expired Permit"),c=x.fine("LANE","Restricted/Emergency Lane");
        check(a.amount==250&&b.amount==350&&c.amount==500&&c.photoData==photo,"fine amounts & evidence");
        check(x.state().fines.size()==3,"fines");
    });
    test("AT-10 both suspension thresholds",[](Fixture& x){
        auto p=x.permit(1,"ONE"),q=x.permit(2,"TWO");
        for(int i=0;i<3;++i)x.fine("ONE");
        for(int i=0;i<2;++i)x.fine("TWO","Restricted/Emergency Lane");
        auto d=x.state();check(unpaidBalance(d,1)==std::make_pair(3,750)&&unpaidBalance(d,2)==std::make_pair(2,1000),"balances");check(d.permits.at(p.id).status=="Suspended"&&d.permits.at(q.id).status=="Suspended","suspension");
    });
    test("AT-11 fine payment and appeal decisions",[](Fixture& x){
        x.reg(1,"A");x.reg(2,"B");x.reg(7,"C");auto a=x.fine("A"),b=x.fine("B","Expired Permit"),c=x.fine("C","Expired Permit");
        x.app.enforcement.pay(1,a.id,true);
        auto ba=x.app.enforcement.appeal(2,b.id,"Incorrect");auto ca=x.app.enforcement.appeal(7,c.id,"Incorrect");
        x.app.enforcement.reviewAppeal(4,ba.id,true,"Accepted");x.app.enforcement.reviewAppeal(4,ca.id,false,"Rejected");
        auto d=x.state();check(d.fines.at(a.id).status=="Paid"&&d.fines.at(b.id).status=="Cancelled"&&d.fines.at(c.id).status=="Unpaid","statuses");
        check(unpaidBalance(d,1).second==0&&unpaidBalance(d,2).second==0&&unpaidBalance(d,7).second==350,"balances");
    });
    test("AT-12 QR and LPR entry",[](Fixture& x){
        auto p=x.permit(2,"FAC");
        for(auto method:{"QR","Plate"}){Text token=Text(method)=="QR"?p.qr:"FAC";auto r=x.scan("A","entry",method,token);check(x.zone("A").occupied==0&&x.zone("A").reserved==1,"reserved");x.app.gate.confirm(3,r.reservation);check(x.zone("A").free==99,"confirmed");x.passage("A","exit",method,token);}
        check(x.state().gateEvents.size()==4,"event count");
    });
    test("AT-13 all five entry denials",[](Fixture& x){
        auto p=x.permit(1,"ONE");x.reg(1,"TWO");
        check(has(x.scan("A","entry","QR",p.qr,false).reason,"Wrong Zone"),"wrong zone");
        x.passage("B","entry","Plate","ONE");check(has(x.scan("B","entry","Plate","TWO",false).reason,"linked vehicle"),"second");x.passage("B","exit","Plate","ONE");
        x.baseline("B",200);check(has(x.scan("B","entry","QR",p.qr,false).reason,"Full")&&x.zone("B").occupied==200,"full");x.baseline("B",0);
        for(int i=0;i<3;++i)x.fine("ONE");
        check(has(x.scan("B","entry","QR",p.qr,false).reason,"Suspended"),"suspended");
        x.now=parseTime("2027-02-01T09:00:00");check(has(x.scan("B","entry","QR",p.qr,false).reason,"Expired")&&x.zone("B").occupied==0,"expired");
    });
    test("AT-14 reject then decline/retry",[](Fixture& x){
        x.reg(1,"ONE");x.reg(2,"TWO");auto a=x.app.permits.apply(1,"ONE","Fall 2026"),b=x.app.permits.apply(2,"TWO","Fall 2026");
        x.app.permits.review(4,a.id,false,"Rejected");denied([&]{x.app.permits.pay(1,a.id,true);});
        x.app.permits.review(4,b.id,true);check(!x.app.permits.pay(2,b.id,false).isSuccessful(),"decline");
        check(x.state().permits.at(b.id).status=="Awaiting Payment","status");
        x.app.permits.pay(2,b.id,true);auto p=x.state().permits.at(b.id);check(p.status=="Active"&&!p.qr.empty(),"activation");denied([&]{x.app.permits.pay(2,b.id,true);});
    });
    test("AT-15 exit replay is idempotent",[](Fixture& x){
        auto p=x.permit(1,"ONE");
        for(auto method:{"QR","Plate"}){x.baseline("B",189);x.passage("B","entry","Plate","ONE");auto start=steady_clock::now();auto id=x.passage("B","exit",method,Text(method)=="QR"?p.qr:"ONE");
            check(x.zone("B").occupied==189&&x.zone("B").free==11&&steady_clock::now()-start<seconds(5),"exit");check(has(x.app.gate.confirm(3,id),"Already confirmed")&&x.zone("B").occupied==189,"replay");}
    });
    test("AT-16 manual and outage reconciliation",[](Fixture& x){
        x.permit(1,"ONE");x.scan("B","entry","Plate","",false);x.passage("B","entry","Plate","ONE",true);
        check(x.state().manualQueue.size()==1&&x.app.gate.sync(3,"B")==1&&x.app.gate.sync(3,"B")==0,"manual sync");
        x.passage("B","exit","Plate","ONE");x.app.gate.setManual(3,"B");x.scan("B","entry","Plate","ONE",false);
        x.passage("B","entry","Plate","ONE",true);check(x.zone("B").occupied==1&&x.zone("B").status=="Manual","manual count");
        check(x.app.gate.sync(3,"B")==1&&x.app.gate.sync(3,"B")==0&&x.zone("B").status=="Available","outage sync");
    });
    test("AT-17 appeal day 14/15 and reinstatement",[](Fixture& x){
        auto p=x.permit(1,"ONE");auto a=x.fine("ONE"),b=x.fine("ONE");x.fine("ONE");
        x.now=parseTime("2026-12-29T12:00:00");auto appeal=x.app.enforcement.appeal(1,a.id,"Day 14");check(unpaidBalance(x.state(),1)==std::make_pair(3,750),"appealed included");
        x.app.enforcement.reviewAppeal(4,appeal.id,true,"Accepted");check(unpaidBalance(x.state(),1)==std::make_pair(2,500)&&x.state().permits.at(p.id).status=="Active","reinstated");
        x.now=parseTime("2026-12-30T12:00:00");denied([&]{x.app.enforcement.appeal(1,b.id,"Day 15");},"deadline");
    });
    test("REG-01 concurrent last space and abandon",[](Fixture& x){
        x.permit(2,"A1");int other=x.app.admin.addUser(5,"Second faculty","fac2@campus.demo","0100","FacultyStaff","Password123!","CS",true);x.permit(other,"A2");
        x.baseline("A",99);auto request=[&](Text plate){return x.app.gate.scan(3,"A","entry","Plate",plate);};
        auto a=std::async(std::launch::async,request,"A1");auto b=std::async(std::launch::async,request,"A2");auto r=a.get(),s=b.get();
        check(r.opened!=s.opened,"last space race");x.app.gate.abandon(3,r.opened?r.reservation:s.reservation);check(x.zone("A").reserved==0,"abandon");
    });
    test("REG-02 persistence backup restore",[](Fixture& x){
        x.reg(1,"ONE");auto name=x.app.admin.backup(5);x.reg(1,"TWO");
        Application reloaded(x.app.repo.path(),[&]{return x.now;});check(reloaded.snapshot().vehicles.size()==2,"reload");
        reloaded.admin.restore(5,name);check(reloaded.snapshot().vehicles.size()==1,"restore");
        std::ifstream f(x.app.repo.path());Text raw((std::istreambuf_iterator<char>(f)),{});check(!has(raw,"Campus123!"),"plaintext password");
    });
    test("REG-03 role and owner access",[](Fixture& x){
        auto p=x.permit(1,"ONE");denied([&]{x.app.permits.review(1,p.id,true);},"Access denied");
        denied([&]{x.app.gate.scan(1,"B","entry","Plate","ONE");},"Access denied");
        denied([&]{x.app.accounts.updateVehicle(7,"ONE","NEW","M","M","C",2020);},"not your vehicle");
        denied([&]{x.app.admin.backup(1);},"Access denied");denied([&]{x.app.permits.issueGuest(1,"X","010","G",dateOf(x.now),"CS");},"Access denied");
    });
    test("REG-04 SIS denial and invalid evidence",[](Fixture& x){
        x.app.repo.write([&](State& d){const auto p=d.users.at(1);d.users[1]=createPerson(p->role(),1,p->getFullName(),p->getEmail(),p->getPhone(),p->passwordRecord(),true,false,p->getDepartment());});
        denied([&]{x.reg(1,"ONE");},"SIS");
        denied([&]{x.app.enforcement.recordViolation(3,"X","Wrong Zone",timestamp(x.now),"D","");},"Photo");auto corrupt=photo;corrupt[corrupt.size()-12]=corrupt[corrupt.size()-12]=='A'?'B':'A';
        denied([&]{x.app.enforcement.recordViolation(3,"X","Wrong Zone",timestamp(x.now),"D",corrupt);});
        check(x.state().fines.empty(),"fine persisted");
    });
    test("REG-05 student first come quota",[](Fixture& x){
        x.app.admin.configureZone(4,"B",1,"Online");x.reg(1,"ONE");x.reg(7,"TWO");
        auto p=x.app.permits.apply(1,"ONE","Fall 2026");denied([&]{x.app.permits.apply(7,"TWO","Fall 2026");},"capacity is full");
        x.app.permits.review(4,p.id,false,"Rejected");check(x.app.permits.apply(7,"TWO","Fall 2026").status=="Pending","quota release");
    });
    test("REG-06 reservation timeout and duplicate guest",[](Fixture& x){
        auto g=x.guest(),h=x.guest();check(g.id==h.id&&x.state().smsOutbox.size()==1,"duplicate guest");
        auto r=x.scan("V","entry","QR",g.qr);x.now+=91;denied([&]{x.app.gate.confirm(3,r.reservation);},"expired");check(x.zone("V").reserved==0,"expired hold");
    });
    test("REG-07 expired permit exit and declined fine",[](Fixture& x){
        auto p=x.permit(2,"FAC");x.passage("A","entry","QR",p.qr);x.now=parseTime("2027-02-01T09:00:00");x.passage("A","exit","QR",p.qr);
        auto f=x.fine("FAC");check(!x.app.enforcement.pay(2,f.id,false).isSuccessful()&&x.state().fines.at(f.id).status=="Unpaid","decline");
    });
    test("REG-08 future guest and permit",[](Fixture& x){
        x.reg(1,"ONE");auto p=x.app.permits.apply(1,"ONE","Spring 2027");x.app.permits.review(4,p.id,true);x.app.permits.pay(1,p.id,true);
        check(has(x.scan("B","entry","QR",x.state().permits.at(p.id).qr,false).reason,"not Active"),"future semester");
        auto g=x.app.permits.issueGuest(2,"X","010","G","2026-12-16","CS");check(has(x.scan("V","entry","QR",g.qr,false).reason,"not valid"),"future guest");
    });
    test("REG-09 password change and inactive account",[](Fixture& x){
        x.app.accounts.changePassword(1,"Campus123!","NewPass123!");denied([&]{x.app.accounts.login("student@campus.demo","Campus123!");});check(x.app.accounts.login("student@campus.demo","NewPass123!")==1,"new password");
        x.app.admin.setActive(5,1,false);denied([&]{x.app.accounts.login("student@campus.demo","NewPass123!");});
    });
    test("REG-10 unknown plate, reminder, backup",[](Fixture& x){
        auto f=x.fine("UNKNOWN");check(f.owner==0&&f.amount==0,"flag only");
        x.permit(1,"ONE");x.now=parseTime("2027-01-25T09:00:00");x.app.tick();bool notified=false;for(const auto& n:x.state().notifications)if(has(n.message,"expires on"))notified=true;
        check(notified&&!x.app.admin.backups().empty(),"reminder/backup");
    });
    test("REG-11 zone lifecycle",[](Fixture& x){
        x.app.admin.configureZone(4,"V",40,"Closed");x.app.admin.deleteZone(4,"V");denied([&]{x.guest();},"unavailable");
        x.app.admin.addZone(4,"V",25);check(x.zone("V").total==25,"add");x.guest();x.app.admin.configureZone(4,"V",25,"Closed");denied([&]{x.app.admin.deleteZone(4,"V");},"live credentials");
    });
    test("REG-12 guest bypass forbidden",[](Fixture& x){
        x.permit(1,"ONE");denied([&]{x.guest("ONE");},"regular permit");x.guest("GUEST");denied([&]{x.reg(7,"GUEST");},"guest pass");
    });
    test("REG-13 QR matrix and complex store reload",[](Fixture& x){
        auto p=x.permit(1,"ONE");x.passage("B","entry","QR",p.qr);auto f=x.fine("ONE");auto a=x.app.enforcement.appeal(1,f.id,"Review");auto g=x.guest();
        Application r(x.app.repo.path(),[&]{return x.now;});auto d=r.snapshot();check(d.inside.at("ONE")=="B"&&d.fines.at(f.id).photoData==photo&&d.appeals.at(a.id).status=="Pending"&&d.guests.at(g.id).qr==g.qr,"rich data reload");
        auto matrix=qrMatrix("QR-0123456789ABCDEF");check(matrix.size()==21&&matrix[0][0]==1&&matrix[1][1]==0,"QR matrix");
        std::ofstream output(x.root/"matrix.txt");for(auto& row:matrix){for(int bit:row)output<<bit;output<<'\n';}
    });
    if(pass+fail==0){std::cerr<<"Unknown test case: "<<selected<<'\n';return 2;}
    std::cout<<"TOTAL "<<pass<<" passed, "<<fail<<" failed\n";return fail?1:0;
}

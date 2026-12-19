#pragma once
#include "Repository.h"
#include <functional>
namespace campus {
using Clock=std::function<Time()>;
class SISGateway {
public:virtual ~SISGateway()=default;virtual bool verify(const Person&) const=0;
};
class MockSIS final:public SISGateway {
public:bool verify(const Person& p) const override {return p.verifyStatus();}
};
class PaymentGateway {
public:virtual ~PaymentGateway()=default;virtual std::pair<Text,Text> charge(int amount,bool success) const=0;
};
class MockPayment final:public PaymentGateway {
public:std::pair<Text,Text> charge(int amount,bool success) const override;
};
const Person& actor(const State&,int uid,const char* permission="");
template<class Map,class Key> auto& get(Map& m,const Key& key,const char* label) {
    auto it=m.find(key);if(it==m.end())throw RuleError(Text("Unknown ")+label+".");return it->second;
}
Text nextId(State&,const Text& prefix);
void notify(State&,int uid,const Text& message,Time now);
bool refresh(State&,Time now);
std::pair<int,int> unpaidBalance(const State&,int uid);
void updateSuspension(State&,int uid,Time now);
std::map<Text,Text> presentPlates(const State&);
int effectiveOccupancy(const State&,const Text& zone);
int reservedCount(const State&,const Text& zone);
int fineRate(const Text& type);
std::vector<unsigned char> decodeBase64(const Text& input);
Text encodeBase64(const std::vector<unsigned char>& data);
int integer(const Text& value,const Text& label);

class Service {
protected:
    Repository& repo;
    Clock clock;
public:Service(Repository& r,Clock c):repo(r),clock(std::move(c)){}
};
class AccountService:public Service {
    const SISGateway& sis;
    void validateVehicle(const Text& plate,const Text& make,const Text& model,const Text& color,int year) const;
public:
    AccountService(Repository& r,Clock c,const SISGateway& s):Service(r,c),sis(s){}
    int login(const Text& email,const Text& password) const;
    void changePassword(int uid,const Text& oldPassword,const Text& newPassword);
    Vehicle registerVehicle(int uid,Text plate,Text make,Text model,Text color,int year);
    Vehicle updateVehicle(int uid,Text oldPlate,Text plate,Text make,Text model,Text color,int year);
};
class PermitService:public Service {
    const SISGateway& sis;const PaymentGateway& gateway;
public:
    PermitService(Repository& r,Clock c,const SISGateway& s,const PaymentGateway& g):Service(r,c),sis(s),gateway(g){}
    Permit apply(int uid,Text plate,const Text& semester,const Text& renewal="");
    Permit review(int uid,const Text& id,bool approve,Text comment="");
    Payment pay(int uid,const Text& id,bool success);
    void cancel(int uid,const Text& id);
    GuestPermit issueGuest(int uid,Text name,Text phone,Text plate,Text visit,Text department);
};
class GateService:public Service {
public:
    using Service::Service;
    GateDecision scan(int uid,const Text& zone,const Text& direction,const Text& method,Text credential,bool manual=false);
    Text confirm(int uid,const Text& id);
    void abandon(int uid,const Text& id);
    void setManual(int uid,const Text& zone);
    int sync(int uid,const Text& zone);
    std::vector<ZoneInfo> dashboard();
};
class EnforcementService:public Service {
    const PaymentGateway& gateway;
public:
    EnforcementService(Repository& r,Clock c,const PaymentGateway& g):Service(r,c),gateway(g){}
    std::map<Text,Text> lookup(int uid,Text plate);
    Fine recordViolation(int uid,Text plate,Text type,Text when,Text description,const Text& photo);
    Payment pay(int uid,const Text& id,bool success);
    Appeal appeal(int uid,const Text& id,Text reason);
    Appeal reviewAppeal(int uid,const Text& id,bool accept,Text comment);
    void cancelFine(int uid,const Text& id,Text reason);
};
class AdminService:public Service {
    fs::path backupDir() const;
public:
    using Service::Service;
    void configureZone(int uid,const Text& name,int capacity,const Text& mode);
    void addZone(int uid,const Text& name,int capacity);
    void deleteZone(int uid,const Text& name);
    void setFee(int uid,int amount);
    int addUser(int uid,Text name,Text email,Text phone,const Text& role,const Text& password,Text department,bool verified);
    void setActive(int uid,int target,bool active);
    void setRole(int uid,int target,const Text& role);
    void resetPassword(int uid,int target,const Text& password);
    Text backup(int uid=0);
    void dailyBackup();
    std::vector<Text> backups() const;
    void restore(int uid,const Text& name);
    std::map<Text,int> report(int uid);
};
Payment recordPayment(State&,const PaymentGateway&,int owner,int amount,const Text& purpose,const Text& target,bool success,Time now);
class Application {
    MockSIS defaultSis;
    MockPayment defaultPayment;
public:
    Repository repo;
    Clock clock;
    AccountService accounts;
    PermitService permits;
    GateService gate;
    EnforcementService enforcement;
    AdminService admin;
    explicit Application(fs::path path,Clock c=systemNow,const State* initial=nullptr,
        const SISGateway* sis=nullptr,const PaymentGateway* payment=nullptr);
    State snapshot();
    void tick();
};
}

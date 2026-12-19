#pragma once
#include <string>
#include <vector>
#include <map>
#include <set>
#include <memory>
#include <stdexcept>
#include <ctime>

namespace campus {
using Text = std::string;
using Time = std::time_t;
class RuleError : public std::runtime_error {
public: using std::runtime_error::runtime_error;
};

Text hashPassword(const Text& password);
bool verifyPassword(const Text& password, const Text& encoded);
Text randomHex(std::size_t count);

class Person {
    int id_;
    Text name_, email_, phone_, passwordHash_;
    bool active_, verified_;
    Text department_, studyLevel_;
public:
    Person(int id, Text name, Text email, Text phone, Text hash, bool active=true,
           bool verified=true, Text department="", Text level="Undergraduate");
    virtual ~Person() = default;
    virtual Text role() const = 0;
    virtual std::set<Text> permissions() const = 0;
    virtual std::shared_ptr<Person> clone() const = 0;
    int getID() const { return id_; }
    const Text& getFullName() const { return name_; }
    const Text& getEmail() const { return email_; }
    const Text& getPhone() const { return phone_; }
    const Text& getDepartment() const { return department_; }
    const Text& getStudyLevel() const { return studyLevel_; }
    const Text& passwordRecord() const { return passwordHash_; }
    bool isActive() const { return active_; }
    bool verifyStatus() const { return active_ && verified_; }
    bool isVerified() const { return verified_; }
    bool checkPassword(const Text& password) const;
    void changePassword(const Text& password);
    void setActive(bool value) { active_ = value; }
    bool can(const Text& permission) const { return permissions().count(permission) != 0; }
};

class Driver : public Person {
public:
    using Person::Person;
    static constexpr int maxVehicle=2;
    virtual Text getAllowedZone() const = 0;
    std::set<Text> permissions() const override;
    void registerVehicle(int owned) const;
};
class Student final : public Driver {
public:
    using Driver::Driver;
    Text role() const override { return "Student"; }
    Text getAllowedZone() const override { return "B"; }
    int getStudentID() const { return getID(); }
    std::shared_ptr<Person> clone() const override { return std::make_shared<Student>(*this); }
};
class FacultyStaff final : public Driver {
public:
    using Driver::Driver;
    Text role() const override { return "FacultyStaff"; }
    Text getAllowedZone() const override { return "A"; }
    int getEmployeeID() const { return getID(); }
    std::set<Text> permissions() const override;
    std::shared_ptr<Person> clone() const override { return std::make_shared<FacultyStaff>(*this); }
};
class SecurityOfficer final : public Person {
public:
    using Person::Person;
    Text role() const override { return "SecurityOfficer"; }
    int getBadgeNumber() const { return getID(); }
    std::set<Text> permissions() const override;
    std::shared_ptr<Person> clone() const override { return std::make_shared<SecurityOfficer>(*this); }
};
class ParkingAdmin final : public Person {
public:
    using Person::Person;
    Text role() const override { return "ParkingAdmin"; }
    int getEmployeeID() const { return getID(); }
    std::set<Text> permissions() const override;
    std::shared_ptr<Person> clone() const override { return std::make_shared<ParkingAdmin>(*this); }
};
class SystemAdmin final : public Person {
public:
    using Person::Person;
    Text role() const override { return "SystemAdmin"; }
    int getEmployeeID() const { return getID(); }
    std::set<Text> permissions() const override;
    std::shared_ptr<Person> clone() const override { return std::make_shared<SystemAdmin>(*this); }
};
class UniversityManagement final : public Person {
public:
    using Person::Person;
    Text role() const override { return "UniversityManagement"; }
    std::set<Text> permissions() const override { return {"dashboard","reports"}; }
    std::shared_ptr<Person> clone() const override { return std::make_shared<UniversityManagement>(*this); }
};
std::shared_ptr<Person> createPerson(const Text& role, int id, const Text& name, const Text& email,
    const Text& phone, const Text& hash, bool active, bool verified, const Text& department, const Text& level="Undergraduate");

class Vehicle {
public:
    Text plate, make, model, color;
    int year=0, owner=0;
    void updateVehicleInfo(const Text& p,const Text& m,const Text& mo,const Text& c,int y);
};

class Permit {
public:
    Text id, plate, zone, semester, startDate, expiryDate, issueDate, qr, comment, renewedFrom;
    int owner=0, fee=0;
    bool reminderSent=false;
    Text status="Pending";
    virtual ~Permit() = default;
    virtual bool isExpired(Time now) const;
    virtual bool isActive(Time now) const;
    void approve();
    void reject(const Text& reason);
    void activate(Time now, const Text& credential);
    void suspend();
    void restore(Time now);
    void cancel();
};
class GuestPermit final : public Permit {
public:
    Text guestName, guestPhone, visitDate, hostDepartment;
    bool isExpired(Time now) const override;
    bool isActive(Time now) const override;
    void expireAtEndOfDay(Time now);
};
class ParkingZone {
public:
    Text name, mode="Online";
    int capacity=0, occupied=0;
    int getFreeSpaces() const { return capacity-occupied; }
    bool isFull() const { return getFreeSpaces()==0; }
    void recordEntry();
    void recordExit();
};
class Fine {
public:
    Text id, plate, type, issuedAt, description, photoName, photoData;
    int owner=0, amount=0, officer=0;
    Text status="Unpaid";
    void markAsPaid();
    void markAsAppealed();
    void cancelFine();
    bool isPaid() const { return status=="Paid"; }
};
class Payment {
public:
    Text id, purpose, target, transactionRef, status, paidAt;
    int owner=0, amount=0;
    bool isSuccessful() const { return status=="Success"; }
};
class Appeal {
public:
    Text id, fineId, reason, submittedAt, comment, responseAt;
    int owner=0;
    Text status="Pending";
    void resolve(bool accepted, const Text& why, Time now);
};

// Supporting records, not replacements for the UML domain classes.
struct Notification { int owner=0; Text message, at, channel="In-app"; };
struct GateEvent {
    Text id, plate, zone, direction, method, state="Reserved", confirmedAt;
    int owner=0;
    bool manual=false;
    Time created=0, expires=0;
};
struct GateDecision { bool opened=false; Text reason, reservation; };
struct Denial { Text zone, at, reason; };
struct ZoneInfo { Text zone,status,nearest; int total=0,occupied=0,free=0,reserved=0,synced=0; };
struct Semester { Text name,start,end; };

Text timestamp(Time time);
Text dateOf(Time time);
Time parseTime(const Text& value);
Time systemNow();
std::vector<Semester> semesters(Time now);
Text required(Text value, const Text& label);
Text normalizePlate(Text value);
Text lower(Text value);
long long daysBetween(const Text& start, const Text& end);
bool liveStatus(const Text& status);
}

#pragma once
#include "Models.h"
#include <filesystem>
#include <mutex>
#include <type_traits>
#include <functional>
#include <utility>

namespace campus {
namespace fs=std::filesystem;
struct State {
    int next=1, permitFee=300;
    std::map<int,std::shared_ptr<Person>> users;
    std::map<Text,Vehicle> vehicles;
    std::map<Text,Permit> permits;
    std::map<Text,GuestPermit> guests;
    std::map<Text,ParkingZone> zones;
    std::map<Text,Fine> fines;
    std::map<Text,Payment> payments;
    std::map<Text,Appeal> appeals;
    std::vector<Notification> notifications;
    std::vector<Notification> smsOutbox;
    std::map<Text,Text> inside;
    std::map<Text,GateEvent> reservations;
    std::vector<GateEvent> manualQueue, gateEvents;
    std::vector<Denial> denials;
    State deepCopy() const;
};
State demoState();
class Repository {
    fs::path path_;
    mutable std::mutex mutex_;
    State data_;
    static State loadFile(const fs::path& path);
    static void saveFile(const fs::path& path,const State& data);
public:
    explicit Repository(fs::path path,const State* initial=nullptr);
    Repository(const Repository&)=delete;
    State snapshot() const;
    const fs::path& path() const { return path_; }
    template<class F> auto write(F action) {
        std::lock_guard<std::mutex> lock(mutex_);
        State working=data_.deepCopy();
        using R=std::invoke_result_t<F,State&>;
        if constexpr(std::is_void_v<R>) {
            action(working);saveFile(path_,working);data_=std::move(working);
        } else {
            R result=action(working);saveFile(path_,working);data_=std::move(working);return result;
        }
    }
    template<class F> void maintain(F action) {
        std::lock_guard<std::mutex> lock(mutex_);
        State working=data_.deepCopy();
        if(action(working)) {saveFile(path_,working);data_=std::move(working);}
    }
    // Read-only operations never expose mutable repository objects.
    void backup(const fs::path& to) const;
    void restore(const fs::path& from);
};
}

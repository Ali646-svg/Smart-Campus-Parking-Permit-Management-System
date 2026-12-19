#pragma once
#include "Services.h"
namespace campus {
class WebView {
public:
    static bool hasPage(const Text& page);
    static Text login(const Text& csrf,const Text& message="");
    static Text page(Application& app,const Person& user,const Text& page,const Text& csrf,
        const Text& message="",bool error=false,const std::map<Text,Text>& lookup={});
    static Text dashboardJSON(const std::vector<ZoneInfo>& zones);
};
}

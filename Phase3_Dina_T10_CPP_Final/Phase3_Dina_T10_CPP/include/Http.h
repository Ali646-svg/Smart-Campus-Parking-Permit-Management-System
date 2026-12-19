#pragma once
#include "View.h"
#include <map>
namespace campus {
using Fields=std::map<Text,Text>;
struct HttpRequest {Text method,path,body;Fields headers;};
struct HttpResponse {
    int status=200;
    Text contentType="text/html; charset=utf-8",body;
    Fields headers;
};
class WebController {
    struct Session {int user=0;Text csrf,message;bool error=false;Time expires=0;Fields lookup;};
    Application& app;
    fs::path assets;
    std::map<Text,Session> sessions;
    Text dispatch(int uid,const Text& action,const Fields& values,Session& session);
    static Fields parseForm(const Text& body);
public:
    WebController(Application& a,fs::path staticDirectory):app(a),assets(std::move(staticDirectory)){}
    HttpResponse handle(const HttpRequest& request);
};
class HttpServer {
    WebController& controller;
    Application& app;
public:
    HttpServer(WebController& c,Application& a):controller(c),app(a){}
    void run(int port);
};
}

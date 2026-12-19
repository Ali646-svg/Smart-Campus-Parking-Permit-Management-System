#include "Http.h"
#include <iostream>
#include <sstream>
#include <array>
#include <algorithm>
#include <chrono>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib,"ws2_32.lib")
using Socket=SOCKET;
constexpr Socket invalidSocket=INVALID_SOCKET;
static void closeSocket(Socket s){closesocket(s);}
#else
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <unistd.h>
#include <signal.h>
using Socket=int;
constexpr Socket invalidSocket=-1;
static void closeSocket(Socket s){close(s);}
#endif

namespace campus {
namespace {
class SocketGuard {
    Socket s_;
public:explicit SocketGuard(Socket s):s_(s){}~SocketGuard(){if(s_!=invalidSocket)closeSocket(s_);}
    Socket get() const{return s_;}
    SocketGuard(const SocketGuard&)=delete;
};
static Text trim(Text s){auto a=s.find_first_not_of(" \t\r\n");if(a==Text::npos)return "";return s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);}
static HttpRequest readRequest(Socket client){
    std::array<char,8192> buf{};Text content;size_t end=Text::npos;
    while((end=content.find("\r\n\r\n"))==Text::npos){
        int bytes=static_cast<int>(recv(client,buf.data(),static_cast<int>(buf.size()),0));
        if(bytes<=0)throw RuleError("Incomplete request.");
        content.append(buf.data(),static_cast<size_t>(bytes));
        if(content.size()>32768)throw RuleError("Request headers too large.");
    }
    std::istringstream headers(content.substr(0,end));HttpRequest request;Text line,version;
    std::getline(headers,line);std::istringstream first(line);if(!(first>>request.method>>request.path>>version)||request.path.empty()||request.path[0]!='/'||version.rfind("HTTP/",0)!=0)throw RuleError("Invalid request line.");
    while(std::getline(headers,line)){
        auto delim=line.find(':');if(delim==Text::npos)throw RuleError("Invalid header.");
        Text key=lower(trim(line.substr(0,delim)));if(request.headers.count(key))throw RuleError("Duplicate header.");
        request.headers[key]=trim(line.substr(delim+1));
    }
    if(request.headers.count("transfer-encoding"))throw RuleError("Chunked requests not supported.");
    if(request.headers.count("host")){
        const auto& host=request.headers.at("host");if(host!="localhost"&&host!="127.0.0.1"&&host.rfind("localhost:",0)!=0&&host.rfind("127.0.0.1:",0)!=0)throw RuleError("Use localhost.");
    }
    int length=request.headers.count("content-length")?integer(request.headers.at("content-length"),"Content length"):0;
    if(length<0||length>2000000)throw RuleError("Request too large.");
    request.body=content.substr(end+4);
    while(request.body.size()<static_cast<size_t>(length)){
        int bytes=static_cast<int>(recv(client,buf.data(),static_cast<int>(buf.size()),0));
        if(bytes<=0)throw RuleError("Incomplete request body.");
        request.body.append(buf.data(),static_cast<size_t>(bytes));
    }
    request.body.resize(static_cast<size_t>(length));return request;
}
static Text reason(int code){switch(code){case 200:return "OK";case 303:return "See Other";case 400:return "Bad Request";case 401:return "Unauthorized";case 403:return "Forbidden";case 404:return "Not Found";case 405:return "Method Not Allowed";default:return "Internal Server Error";}}
static void writeResponse(Socket socket,const HttpResponse& r){
    std::ostringstream o;o<<"HTTP/1.1 "<<r.status<<" "<<reason(r.status)<<"\r\nContent-Type: "<<r.contentType<<"\r\nContent-Length: "<<r.body.size()<<"\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nContent-Security-Policy: default-src 'none'; style-src 'self'; script-src 'self'; img-src 'self' data:; connect-src 'self'; form-action 'self'; base-uri 'none'; frame-ancestors 'none'\r\n";
    for(const auto& [k,v]:r.headers)o<<k<<": "<<v<<"\r\n";
    o<<"\r\n"<<r.body;Text bytes=o.str();
    size_t total=0;while(total<bytes.size()){
        int count=static_cast<int>(send(socket,bytes.data()+total,static_cast<int>(std::min<size_t>(bytes.size()-total,32768)),0));
        if(count<=0)break;
        total+=static_cast<size_t>(count);
    }
}
}
void HttpServer::run(int port) {
#ifdef _WIN32
    WSADATA w{};if(WSAStartup(MAKEWORD(2,2),&w)!=0)throw std::runtime_error("Winsock startup failed.");
    struct WSACleanupGuard {~WSACleanupGuard(){WSACleanup();}} cleanup;
#else
    signal(SIGPIPE,SIG_IGN);
#endif
    SocketGuard server(socket(AF_INET,SOCK_STREAM,IPPROTO_TCP));if(server.get()==invalidSocket)throw std::runtime_error("Socket creation failed.");
    int enable=1;
#ifdef _WIN32
    setsockopt(server.get(),SOL_SOCKET,SO_EXCLUSIVEADDRUSE,reinterpret_cast<const char*>(&enable),sizeof(enable));
#else
    setsockopt(server.get(),SOL_SOCKET,SO_REUSEADDR,&enable,sizeof(enable));
#endif
    sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_port=htons(static_cast<unsigned short>(port));addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    if(bind(server.get(),reinterpret_cast<sockaddr*>(&addr),sizeof(addr))!=0||listen(server.get(),32)!=0)throw std::runtime_error("Unable to bind localhost port. Try --port 8001.");
    app.tick();std::cout<<"CampusPark C++ running: http://127.0.0.1:"<<port<<"\n"<<std::flush;
    auto last=std::chrono::steady_clock::now();
    while(true){
        fd_set readset;FD_ZERO(&readset);FD_SET(server.get(),&readset);timeval tv{1,0};
#ifdef _WIN32
        int ready=select(0,&readset,nullptr,nullptr,&tv);
#else
        int ready=select(server.get()+1,&readset,nullptr,nullptr,&tv);
#endif
        if(ready<0)throw std::runtime_error("Server select failed.");
        auto now=std::chrono::steady_clock::now();
        if(now-last>=std::chrono::seconds(15)){try{app.tick();}catch(const std::exception& e){std::cerr<<"Maintenance: "<<e.what()<<'\n';}last=now;}
        if(!ready)continue;
        SocketGuard client(accept(server.get(),nullptr,nullptr));if(client.get()==invalidSocket)continue;
#ifdef _WIN32
        DWORD timeout=5000;setsockopt(client.get(),SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&timeout),sizeof(timeout));setsockopt(client.get(),SOL_SOCKET,SO_SNDTIMEO,reinterpret_cast<const char*>(&timeout),sizeof(timeout));
#else
        timeval timeout{5,0};setsockopt(client.get(),SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));setsockopt(client.get(),SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));
#endif
        try{auto req=readRequest(client.get());writeResponse(client.get(),controller.handle(req));}
        catch(const RuleError& e){HttpResponse r;r.status=400;r.contentType="text/plain";r.body=e.what();writeResponse(client.get(),r);}
        catch(const std::exception& e){std::cerr<<"Request failed: "<<e.what()<<'\n';HttpResponse r;r.status=500;r.contentType="text/plain";r.body="Server error.";writeResponse(client.get(),r);}
    }
}
}

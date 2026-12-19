#include "Http.h"
#include <fstream>
#include <sstream>
#include <algorithm>
namespace campus {
static Text value(const Fields& v,const Text& k){auto i=v.find(k);return i==v.end()?"":i->second;}
static bool yes(const Fields& v,const Text& k){return value(v,k)=="yes";}
static HttpResponse response(int code,Text body,Text contentType="text/html; charset=utf-8"){
    HttpResponse r;r.status=code;r.body=std::move(body);r.contentType=std::move(contentType);return r;
}
static HttpResponse redirect(const Text& path){auto r=response(303,"");r.headers["Location"]=path;return r;}
static Text urlDecode(const Text& input){
    Text s;
    auto digit=[](char c)->int{if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;throw RuleError("Invalid form encoding.");};
    for(size_t i=0;i<input.size();++i){char c=input[i];if(c=='+')s+=' ';else if(c=='%'){if(i+2>=input.size())throw RuleError("Invalid form encoding.");s+=static_cast<char>((digit(input[i+1])<<4)|digit(input[i+2]));i+=2;}else s+=c;}
    return s;
}
Fields WebController::parseForm(const Text& body) {
    Fields values;std::size_t begin=0;
    while(begin<body.size()){
        size_t end=body.find('&',begin);if(end==Text::npos)end=body.size();
        auto part=body.substr(begin,end-begin);auto equals=part.find('=');
        Text key=urlDecode(part.substr(0,equals)),v=equals==Text::npos?"":urlDecode(part.substr(equals+1));
        if(key.size()>100||values.size()>30||values.count(key))throw RuleError("Invalid form fields.");
        values[key]=v;begin=end+1;
    }return values;
}
Text WebController::dispatch(int uid,const Text& a,const Fields& v,Session& session){
    auto val=[&](const Text& k){return value(v,k);};
    auto paid=[](const Payment& p){return p.isSuccessful()?"Payment confirmed.":"Payment declined. You may retry.";};
    if(a=="register_vehicle"){auto r=app.accounts.registerVehicle(uid,val("plate"),val("make"),val("model"),val("color"),integer(val("year"),"Year"));return "Vehicle "+r.plate+" registered.";}
    if(a=="update_vehicle"){app.accounts.updateVehicle(uid,val("old_plate"),val("plate"),val("make"),val("model"),val("color"),integer(val("year"),"Year"));return "Vehicle details updated.";}
    if(a=="apply"||a=="renew"){auto p=app.permits.apply(uid,val("plate"),val("semester"),a=="renew"?val("id"):"");return "Permit "+p.id+" submitted for review.";}
    if(a=="review_permit"){auto p=app.permits.review(uid,val("id"),yes(v,"decision"),val("comment"));return "Permit status: "+p.status+".";}
    if(a=="pay_permit")return paid(app.permits.pay(uid,val("id"),yes(v,"approved")));
    if(a=="cancel_permit"){app.permits.cancel(uid,val("id"));return "Permit request cancelled.";}
    if(a=="issue_guest"){auto g=app.permits.issueGuest(uid,val("name"),val("phone"),val("plate"),val("visit_date"),val("department"));return "Guest pass "+g.id+" ready. SMS simulation recorded.";}
    if(a=="scan"){auto r=app.gate.scan(uid,val("zone"),val("direction"),val("method"),val("credential"),yes(v,"manual"));return Text(r.opened?"OPEN: ":"CLOSED: ")+r.reason;}
    if(a=="confirm")return app.gate.confirm(uid,val("id"));
    if(a=="abandon"){app.gate.abandon(uid,val("id"));return "Reservation abandoned; space released.";}
    if(a=="manual_mode"){app.gate.setManual(uid,val("zone"));return "Manual mode enabled.";}
    if(a=="sync")return "Restored connection; "+std::to_string(app.gate.sync(uid,val("zone")))+" manual events reconciled.";
    if(a=="lookup"){session.lookup=app.enforcement.lookup(uid,val("plate"));return "Lookup complete.";}
    if(a=="violation"){auto f=app.enforcement.recordViolation(uid,val("plate"),val("kind"),val("timestamp"),val("description"),val("photo"));return "Violation "+f.id+" recorded. "+(f.owner?"Fine: "+std::to_string(f.amount)+" EGP.":"Unregistered plate flagged.");}
    if(a=="pay_fine")return paid(app.enforcement.pay(uid,val("id"),yes(v,"approved")));
    if(a=="appeal"){auto p=app.enforcement.appeal(uid,val("id"),val("reason"));return "Appeal "+p.id+" submitted.";}
    if(a=="review_appeal"){auto p=app.enforcement.reviewAppeal(uid,val("id"),yes(v,"decision"),val("comment"));return "Appeal "+p.status+".";}
    if(a=="cancel_fine"){app.enforcement.cancelFine(uid,val("id"),val("reason"));return "Fine cancelled.";}
    if(a=="configure_zone"){app.admin.configureZone(uid,val("zone"),integer(val("capacity"),"Capacity"),val("mode"));return "Zone updated.";}
    if(a=="add_zone"){app.admin.addZone(uid,val("zone"),integer(val("capacity"),"Capacity"));return "Zone created.";}
    if(a=="delete_zone"){app.admin.deleteZone(uid,val("zone"));return "Closed zone removed.";}
    if(a=="set_fee"){app.admin.setFee(uid,integer(val("amount"),"Fee"));return "Permit fee updated for future requests.";}
    if(a=="create_user"){int id=app.admin.addUser(uid,val("name"),val("email"),val("phone"),val("role"),val("password"),val("department"),yes(v,"verified"));return "Account "+std::to_string(id)+" created.";}
    if(a=="set_active"){app.admin.setActive(uid,integer(val("id"),"User ID"),yes(v,"active"));return "Account status updated.";}
    if(a=="set_role"){app.admin.setRole(uid,integer(val("id"),"User ID"),val("role"));return "Role updated.";}
    if(a=="reset_password"){app.admin.resetPassword(uid,integer(val("id"),"User ID"),val("password"));return "Password reset.";}
    if(a=="backup")return "Backup created: "+app.admin.backup(uid)+".";
    if(a=="change_password"){app.accounts.changePassword(uid,val("old"),val("new"));return "Password changed.";}
    throw RuleError("Unknown operation.");
}
HttpResponse WebController::handle(const HttpRequest& request) {
    auto path=request.path.substr(0,request.path.find('?'));
    if(request.method=="GET"&&(path=="/static/style.css"||path=="/static/app.js")){
        std::ifstream file(assets/path.substr(8),std::ios::binary);
        if(!file)return response(404,"Static asset not found.","text/plain");
        std::ostringstream data;data<<file.rdbuf();return response(200,data.str(),path.back()=='s'&&path.substr(path.size()-3)==".js"?"text/javascript":"text/css");
    }
    auto now=systemNow();
    for(auto it=sessions.begin();it!=sessions.end();)if(it->second.expires<=now)it=sessions.erase(it);else ++it;
    Text sid,cookie=value(request.headers,"cookie");
    std::istringstream cs(cookie);Text item;
    while(std::getline(cs,item,';')){auto pos=item.find_first_not_of(" \t");if(pos!=Text::npos)item.erase(0,pos);if(item.rfind("campus_session=",0)==0){sid=item.substr(15);break;}}
    bool newCookie=!sessions.count(sid);
    auto makeSession=[&](int user=0){sid=randomHex(32);sessions[sid]={user,randomHex(32),"",false,now+3600,{}};newCookie=true;};
    if(newCookie)makeSession();
    auto finish=[&](HttpResponse r){if(newCookie)r.headers["Set-Cookie"]="campus_session="+sid+"; Path=/; HttpOnly; SameSite=Strict";return r;};
    Session* session=&sessions.at(sid);session->expires=now+3600;
    auto state=app.snapshot();auto user=state.users.find(session->user);
    bool active=user!=state.users.end()&&user->second->isActive();
    if(!active)session->user=0;
    if(path=="/api/zones"&&request.method=="GET")return finish(active?response(200,WebView::dashboardJSON(app.gate.dashboard()),"application/json"):response(401,"{}","application/json"));
    if(request.method=="GET"){
        if(!active){if(path!="/"&&path!="/login")return finish(redirect("/login"));auto msg=session->message;session->message.clear();return finish(response(200,WebView::login(session->csrf,msg)));}
        if(path=="/"||path=="/login")return finish(redirect("/dashboard"));
        Text page=path.size()>0?path.substr(1):"";
        if(!WebView::hasPage(page))return finish(response(404,"Not found","text/plain"));
        if(page!="profile"&&!user->second->can(page))return finish(response(403,"Access denied for this role.","text/plain"));
        auto result=WebView::page(app,*user->second,page,session->csrf,session->message,session->error,session->lookup);
        session->message.clear();session->error=false;session->lookup.clear();return finish(response(200,result));
    }
    if(request.method!="POST")return finish(response(405,"Method not allowed","text/plain"));
    try{
        if(value(request.headers,"content-type").rfind("application/x-www-form-urlencoded",0)!=0)throw RuleError("Unsupported form submission.");
        auto v=parseForm(request.body);
        if(value(v,"csrf")!=session->csrf)return finish(response(403,"Invalid CSRF token. Reload the form.","text/plain"));
        auto action=value(v,"action");
        if(action=="login"){
            int uid=app.accounts.login(value(v,"email"),value(v,"password"));sessions.erase(sid);makeSession(uid);return finish(redirect("/dashboard"));
        }
        if(!active)return finish(redirect("/login"));
        if(action=="logout"){sessions.erase(sid);makeSession();return finish(redirect("/login"));}
        if(action=="restore"){
            if(!yes(v,"confirm"))throw RuleError("Confirm that current data will be replaced.");
            app.admin.restore(session->user,value(v,"name"));sessions.clear();makeSession();sessions.at(sid).message="Backup restored. Sign in again.";return finish(redirect("/login"));
        }
        session->message=dispatch(session->user,action,v,*session);session->error=false;
    }catch(const RuleError& ex){session->message=ex.what();session->error=true;}
    catch(const std::exception&){session->message="Operation failed. Review the input and storage.";session->error=true;}
    if(path=="/login")return finish(redirect("/login"));
    return finish(redirect(WebView::hasPage(path.empty()?"":path.substr(1))?path:"/dashboard"));
}
}

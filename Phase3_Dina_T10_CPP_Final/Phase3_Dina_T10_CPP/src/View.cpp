#include "View.h"
#include "QR.h"
#include <algorithm>
#include <sstream>
namespace campus {
using Choice=std::vector<std::pair<Text,Text>>;
using Row=std::vector<Text>;
using Rows=std::vector<Row>;
static Text esc(const Text& s){Text r;for(char c:s)switch(c){case '&':r+="&amp;";break;case '<':r+="&lt;";break;case '>':r+="&gt;";break;case '"':r+="&quot;";break;case '\'':r+="&#39;";break;default:r+=c;}return r;}
static Text n(int v){return std::to_string(v);}
static Text hidden(const Text& key,const Text& value){return "<input type=\"hidden\" name=\""+esc(key)+"\" value=\""+esc(value)+"\">";}
static Text field(const Text& key,const Text& label,const Text& type="text",const Text& value="",bool req=true){
    return "<label>"+esc(label)+"<input type=\""+esc(type)+"\" name=\""+esc(key)+"\" value=\""+esc(value)+"\""+(req?" required":"")+"></label>";
}
static Text select(const Text& key,const Text& label,const Choice& choices,const Text& selected=""){
    Text r="<label>"+esc(label)+"<select name=\""+esc(key)+"\">";for(const auto& [v,labelText]:choices)r+="<option value=\""+esc(v)+"\""+(selected==v?" selected":"")+">"+esc(labelText)+"</option>";return r+"</select></label>";
}
static Text form(const Text& csrf,const Text& action,const Text& fields,const Text& button,const Text& cls=""){
    return "<form method=\"post\" class=\""+esc(cls)+"\">"+hidden("csrf",csrf)+hidden("action",action)+fields+"<button type=\"submit\">"+esc(button)+"</button></form>";
}
static Text panel(const Text& title,const Text& body,const Text& sub=""){
    return "<section class=\"panel\"><h2>"+esc(title)+"</h2>"+(sub.empty()?"":"<p class=\"muted\">"+esc(sub)+"</p>")+body+"</section>";
}
static Text table(const Row& headers,const Rows& rows){
    if(rows.empty())return "<div class=\"empty\">No records yet.</div>";
    Text r="<div class=\"table-wrap\"><table><thead><tr>";for(const auto& h:headers)r+="<th>"+esc(h)+"</th>";r+="</tr></thead><tbody>";
    for(const auto& row:rows){r+="<tr>";for(const auto& c:row)r+="<td>"+c+"</td>";r+="</tr>";}return r+"</tbody></table></div>";
}
static Text badge(Text status){auto cls=lower(status);std::replace(cls.begin(),cls.end(),' ','-');return "<span class=\"status "+esc(cls)+"\">"+esc(status)+"</span>";}
static Text qr(const Text& token){if(token.empty())return "";return "<img class=\"qr\" alt=\"Scannable QR credential\" src=\""+qrDataURI(token)+"\"><small class=\"credential\">"+esc(token)+"</small>";}
static Text evidence(const Fine& f){if(f.photoData.empty())return "-";return "<img class=\"evidence\" alt=\"Photo evidence\" src=\""+esc(f.photoData)+"\">";}
static const std::vector<std::pair<Text,std::pair<Text,Text>>> nav={
    {"dashboard",{"Overview","Parking overview"}},{"vehicles",{"My vehicles","My vehicles"}},{"permits",{"Permits","Parking permits"}},
    {"fines",{"Fines & appeals","Fines and appeals"}},{"guests",{"Guest passes","Visitor permits"}},{"gate",{"Gate simulator","Gate operations"}},
    {"enforcement",{"Violations","Violation enforcement"}},{"review",{"Review requests","Review requests"}},{"zones",{"Zone settings","Zone configuration"}},
    {"reports",{"Reports","Campus reports"}},{"users",{"User accounts","User administration"}},{"backups",{"Backups","Data backups"}},
    {"notifications",{"Notifications","Notifications"}},{"profile",{"Account","Account settings"}}
};
static Text title(const Text& page){for(const auto& [k,t]:nav)if(k==page)return t.second;return "Sign in";}
bool WebView::hasPage(const Text& page){for(const auto& [k,t]:nav)if(k==page)return true;return false;}
static Text layout(const Person* user,const Text& page,const Text& content,const Text& csrf,const Text& message,bool error=false){
    Text flash=message.empty()?"":"<div role=\"alert\" class=\"flash "+Text(error?"error":"")+"\">"+esc(message)+"</div>";
    Text body,brand="<div class=\"brand\"><div class=\"brand-icon\">P</div><div>CampusPark<small>Parking management</small></div></div>";
    if(user){
        Text links;for(const auto& [p,t]:nav)if(p=="profile"||user->can(p))links+="<a class=\""+Text(page==p?"selected":"")+"\" href=\"/"+p+"\">"+esc(t.first)+"</a>";
        body="<div class=\"shell\"><aside>"+brand+"<nav>"+links+"</nav><div class=\"side-foot\"><strong>"+esc(user->getFullName())+"</strong><small>"+esc(user->role())+"</small>"+form(csrf,"logout","","Sign out","logout")+"</div></aside><main><header><div><div class=\"eyebrow\">SMART CAMPUS PARKING</div><h1>"+esc(title(page))+"</h1></div><div class=\"simulation\">C++ local prototype</div></header>"+flash+content+"</main></div>";
    }else body="<main class=\"login\">"+brand+flash+content+"</main>";
    return "<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width, initial-scale=1\"><title>CampusPark | "+esc(title(page))+"</title><link rel=\"stylesheet\" href=\"/static/style.css\"><script defer src=\"/static/app.js\"></script></head><body>"+body+"</body></html>";
}
Text WebView::login(const Text& csrf,const Text& message){
    const Choice accounts={{"student","Student"},{"faculty","Faculty / staff"},{"security","Security officer"},{"parking","Parking administrator"},{"it","System administrator"},{"management","University management"},{"student2","Second student"}};
    Text demo="<div class=\"demo\"><h3>Demo accounts</h3><p>Select a role. Password: <code>Campus123!</code></p>";
    for(const auto& [email,label]:accounts)demo+="<button type=\"button\" class=\"demo-account\" data-email=\""+email+"@campus.demo\">"+label+"</button>";
    demo+="</div>";
    return layout(nullptr,"login",panel("Sign in",form(csrf,"login",field("email","Email","email")+field("password","Password","password"),"Sign in")+demo,"Use a demo account to explore the prototype."),csrf,message,!message.empty());
}
static Text vehicleFields(const Vehicle* v=nullptr){
    return field("plate","Licence plate","text",v?v->plate:"")+field("make","Make","text",v?v->make:"")+field("model","Model","text",v?v->model:"")+field("color","Colour","text",v?v->color:"")+field("year","Year","number",v?n(v->year):"");
}
static Choice zoneChoices(const State& d){Choice choices;for(const auto& [z,r]:d.zones)choices.push_back({z,"Zone "+z});return choices;}
static const Choice checkout={{"yes","Payment succeeds"},{"no","Payment declined"}};
static const Choice roleChoices={{"Student","Student"},{"FacultyStaff","FacultyStaff"},{"SecurityOfficer","SecurityOfficer"},{"ParkingAdmin","ParkingAdmin"},{"SystemAdmin","SystemAdmin"},{"UniversityManagement","UniversityManagement"}};
Text WebView::page(Application& app,const Person& user,const Text& page,const Text& csrf,const Text& message,bool error,const std::map<Text,Text>& lookup){
    auto d=app.snapshot();int uid=user.getID();Text content;
    auto form1=[&](const Text& a,const Text& f,const Text& b,const Text& c=""){return form(csrf,a,f,b,c);};
    auto zones=zoneChoices(d);Choice sems;
    for(const auto& s:semesters(app.clock()))sems.push_back({s.name,s.name+" ("+s.end+")"});
    std::vector<Vehicle> ownVehicles;for(const auto& [k,v]:d.vehicles)if(v.owner==uid)ownVehicles.push_back(v);
    if(page=="dashboard"){
        auto stats=app.gate.dashboard();Text cards;
        for(const auto& z:stats){
            Text label=z.zone=="A"?"Faculty &amp; staff":z.zone=="B"?"Students":"Visitors";
            cards+="<article class=\"zone\" data-zone=\""+z.zone+"\"><div class=\"zone-top\"><h2>Zone "+z.zone+"</h2><span class=\"zone-status\">"+esc(z.status)+"</span></div><p class=\"muted\">"+label+"</p><div class=\"space-count\"><strong data-field=\"free\">"+n(z.free)+"</strong><span>free spaces</span></div><progress max=\""+n(z.total)+"\" value=\""+n(z.occupied)+"\"></progress><div class=\"metrics\"><span>Occupied <b data-field=\"occupied\">"+n(z.occupied)+"</b></span><span>Total <b data-field=\"total\">"+n(z.total)+"</b></span><span>Reserved <b data-field=\"reserved\">"+n(z.reserved)+"</b></span></div><p class=\"nearest\" data-field=\"nearest\">"+(z.nearest.empty()?"":"Nearest open zone: "+z.nearest+" (eligibility still applies)")+"</p></article>";
        }
        content="<div class=\"zone-grid\">"+cards+"</div><p class=\"muted live\">Live occupancy &bull; updates every second</p>";
        if(user.can("vehicles")){
            int active=0;for(const auto& [id,p]:d.permits)if(p.owner==uid&&p.isActive(app.clock()))++active;auto [count,balance]=unpaidBalance(d,uid);
            content+="<div class=\"summary\">"+panel("My vehicles","<strong class=\"big\">"+n(static_cast<int>(ownVehicles.size()))+" / 2</strong><a href=\"/vehicles\">Manage vehicles</a>")+panel("My permits","<strong class=\"big\">"+n(active)+"</strong><a href=\"/permits\">View permits</a>")+panel("Unpaid fines","<strong class=\"big\">"+n(balance)+" EGP</strong><a href=\"/fines\">"+n(count)+" unresolved fines</a>")+"</div>";
        }
    }else if(page=="vehicles"){
        content=panel("Register a vehicle",form1("register_vehicle",vehicleFields(),"Register vehicle","form-grid"),n(static_cast<int>(ownVehicles.size()))+" of 2 registered vehicles");
        Rows rows;for(const auto& v:ownVehicles)rows.push_back({esc(v.plate),esc(v.make+" "+v.model),esc(v.color),n(v.year),"<details><summary>Edit details</summary>"+form1("update_vehicle",hidden("old_plate",v.plate)+vehicleFields(&v),"Save changes","form-grid")+"</details>"});
        content+=panel("My registered vehicles",table({"Plate","Vehicle","Colour","Year","Actions"},rows));
    }else if(page=="permits"){
        Choice cars;for(const auto& v:ownVehicles)cars.push_back({v.plate,v.plate});
        Text apply=cars.empty()?"<a href=\"/vehicles\">Register a vehicle first.</a>":form1("apply",select("plate","Vehicle",cars)+select("semester","Semester",sems),"Submit for review","form-grid");
        content=panel("Apply for a semester permit",apply,"Your assigned zone: "+dynamic_cast<const Driver&>(user).getAllowedZone()+" | Fee: "+n(d.permitFee)+" EGP (simulated)");
        Rows rows;
        for(const auto& [id,p]:d.permits)if(p.owner==uid){
            Text actions;
            if(p.status=="Awaiting Payment")actions+=form1("pay_permit",hidden("id",id)+select("approved","Mock checkout result",checkout),"Simulate payment");
            if(p.status=="Pending"||p.status=="Awaiting Payment")actions+=form1("cancel_permit",hidden("id",id),"Cancel request","inline");
            if(p.status=="Active"||p.status=="Suspended"||p.status=="Expired")actions+=form1("renew",hidden("id",id)+select("semester","Renew for",sems),"Request renewal");
            rows.push_back({esc(id),esc(p.plate),esc(p.zone),esc(p.semester+" / "+p.expiryDate),badge(p.status)+"<small>"+esc(p.comment)+"</small>",qr(p.qr),actions});
        }content+=panel("My permits",table({"Permit ID","Plate","Zone","Semester / expiry","Status","QR code","Actions"},rows));
    }else if(page=="guests"){
        content=panel("Issue a guest pass",form1("issue_guest",field("name","Guest full name")+field("phone","Guest phone","tel")+field("plate","Licence plate")+field("visit_date","Visit date","date",dateOf(app.clock()))+field("department","Host department","text",user.getDepartment()),"Issue guest pass","form-grid"),"Zone V only | expires at 11:59 PM on the visit date");
        Rows rows;for(const auto& [id,g]:d.guests)if(g.owner==uid||user.role()=="SecurityOfficer")rows.push_back({esc(g.guestName),esc(g.plate),esc(g.visitDate+" 23:59"),badge(g.status),qr(g.qr)});
        content+=panel("Guest passes",table({"Visitor","Plate","Expiry","Status","QR"},rows),"SMS delivery is simulated.");
    }else if(page=="gate"){
        content=panel("Scan credential",form1("scan",select("zone","Gate zone",zones)+select("direction","Direction",{{"entry","Entry"},{"exit","Exit"}})+select("method","Scan method",{{"Plate","LPR / plate"},{"QR","QR payload"}})+field("credential","Plate or QR credential")+select("manual","Operation",{{"no","Automatic"},{"yes","Officer manual check"}}),"Scan credential","form-grid"),"Confirm passage separately to update occupancy.");
        Rows rows;for(auto it=d.reservations.rbegin();it!=d.reservations.rend();++it){const auto& r=it->second;Text actions;
            if(r.state=="Reserved")actions=form1("confirm",hidden("id",r.id),"Confirm passage","inline")+form1("abandon",hidden("id",r.id),"Abandon","inline");
            rows.push_back({esc(r.plate),esc(r.zone),esc(r.direction),badge(r.state),actions});}
        content+=panel("Gate decisions & passages",table({"Plate","Zone","Direction","State","Actions"},rows));
        content+=panel("Manual mode & reconciliation",form1("manual_mode",select("zone","Zone",zones),"Simulate outage","form-grid")+form1("sync",select("zone","Restore zone",zones),"Restore and sync manual logs","form-grid"),n(static_cast<int>(d.manualQueue.size()))+" manual passages awaiting reconciliation");
        rows.clear();for(auto it=d.denials.rbegin();it!=d.denials.rend()&&rows.size()<10;++it)rows.push_back({esc(it->at),esc(it->zone),esc(it->reason)});
        content+=panel("Recent denials",table({"Time","Zone","Reason"},rows));
    }else if(page=="enforcement"){
        content=panel("Check a plate",form1("lookup",field("plate","Licence plate"),"Look up vehicle","form-grid"));
        if(!lookup.empty()){Row headers,row;for(const auto& [k,v]:lookup){headers.push_back(k);row.push_back(esc(v));}content+=panel("Lookup result",table(headers,{row}));}
        Text photo="<label>Photo evidence (PNG or JPEG, max 1 MB)<input type=\"file\" accept=\"image/png,image/jpeg\" data-photo required></label>"+hidden("photo","");
        content+=panel("Record violation",form1("violation",field("plate","Licence plate")+select("kind","Violation",{{"Wrong Zone","Wrong Zone - 250 EGP"},{"Expired Permit","Expired Permit - 350 EGP"},{"Restricted/Emergency Lane","Restricted/Emergency Lane - 500 EGP"}})+field("timestamp","Campus date & time","datetime-local",timestamp(app.clock()).substr(0,16))+field("description","Description")+photo,"Issue fine","form-grid photo-form"));
        Rows rows;for(const auto& [id,f]:d.fines)rows.push_back({esc(id),esc(f.plate),esc(f.type),f.owner?n(f.amount)+" EGP":"Flag only",badge(f.status),evidence(f)});
        content+=panel("Recorded violations",table({"Fine ID","Plate","Violation","Amount","Status","Evidence"},rows));
    }else if(page=="fines"){
        auto [count,balance]=unpaidBalance(d,uid);Rows rows;
        for(const auto& [id,f]:d.fines)if(f.owner==uid){
            Text actions;if(f.status=="Unpaid"){
                actions=form1("pay_fine",hidden("id",id)+select("approved","Mock checkout",checkout),"Simulate fine payment");
                bool appealed=false;for(const auto& [aid,a]:d.appeals)if(a.fineId==id)appealed=true;
                if(!appealed)actions+=form1("appeal",hidden("id",id)+field("reason","Appeal reason"),"Submit appeal");
            }rows.push_back({esc(id),esc(f.type),esc(f.issuedAt),n(f.amount),badge(f.status),actions});
        }
        content=panel("Unpaid balance: "+n(balance)+" EGP",table({"Fine","Violation","Date","EGP","Status","Actions"},rows),n(count)+" unpaid or appealed fines | Appeal within 14 days");
        rows.clear();for(const auto& [id,a]:d.appeals)if(a.owner==uid)rows.push_back({esc(id),esc(a.fineId),esc(a.reason),badge(a.status),esc(a.comment)});
        content+=panel("My appeals",table({"Appeal","Fine","Reason","Status","Decision"},rows));
    }else if(page=="review"){
        Rows rows;
        for(const auto& [id,p]:d.permits){Text actions=p.status=="Pending"?form1("review_permit",hidden("id",id)+select("decision","Decision",{{"yes","Approve"},{"no","Reject"}})+field("comment","Comment / rejection reason","text","",false),"Save decision"):"";
            rows.push_back({esc(id),esc(d.users.at(p.owner)->getFullName()),esc(p.zone),esc(p.semester),badge(p.status),actions});}
        content=panel("Permit request queue",table({"Permit","Applicant","Zone","Semester","Status","Review"},rows));
        rows.clear();for(const auto& [id,a]:d.appeals){Text actions=a.status=="Pending"?form1("review_appeal",hidden("id",id)+select("decision","Decision",{{"yes","Accept"},{"no","Reject"}})+field("comment","Admin comment"),"Save decision"):"";rows.push_back({esc(id),esc(a.fineId),esc(a.reason),badge(a.status),actions});}
        content+=panel("Appeal queue",table({"Appeal","Fine","Reason","Status","Review"},rows));
        rows.clear();for(const auto& [id,f]:d.fines){Text actions=(f.status=="Unpaid"||f.status=="Under Appeal")?form1("cancel_fine",hidden("id",id)+field("reason","Cancellation reason"),"Cancel fine"):"";rows.push_back({esc(id),esc(f.plate),n(f.amount),badge(f.status),evidence(f),actions});}
        content+=panel("Fine records",table({"Fine","Plate","Amount","Status","Evidence","Action"},rows));
    }else if(page=="zones"){
        Choice missing,closed;for(const Text z:{"A","B","V"})if(!d.zones.count(z))missing.push_back({z,"Zone "+z});
        for(const auto& [name,z]:d.zones){
            content+=panel("Zone "+name,form1("configure_zone",hidden("zone",name)+field("capacity","Capacity","number",n(z.capacity))+select("mode","Mode",{{"Online","Open"},{"Closed","Closed"}},z.mode),"Update zone","form-grid"),"Current mode: "+z.mode+" | Occupied: "+n(z.occupied));
            if(z.mode=="Closed")closed.push_back({name,"Zone "+name});
        }
        if(!missing.empty())content+=panel("Add campus zone",form1("add_zone",select("zone","Zone",missing)+field("capacity","Capacity","number"),"Create zone","form-grid"));
        if(!closed.empty())content+=panel("Remove closed zone",form1("delete_zone",select("zone","Zone",closed),"Remove empty zone","form-grid"));
        content+=panel("Permit fee",form1("set_fee",field("amount","Semester fee (EGP)","number",n(d.permitFee)),"Update fee","form-grid"));
        content+=panel("Fixed fine policy",table({"Violation","EGP"},{{"Wrong Zone","250"},{"Expired Permit","350"},{"Restricted/Emergency Lane","500"}}),"Phase 1 fixed fines and suspension thresholds are not editable.");
    }else if(page=="reports"){
        Rows rows;for(const auto& [k,v]:app.admin.report(uid))rows.push_back({esc(k),n(v)});
        content=panel("Campus totals",table({"Metric","Value"},rows));rows.clear();
        for(const auto& z:app.gate.dashboard())rows.push_back({esc(z.zone),n(z.total),n(z.occupied),n(z.free),badge(z.status)});
        content+=panel("Parking utilization",table({"Zone","Total","Occupied","Free","Status"},rows));
    }else if(page=="users"){
        content=panel("Create account",form1("create_user",field("name","Full name")+field("email","Email","email")+field("phone","Phone","tel")+select("role","Role",roleChoices)+field("password","Initial password","password")+field("department","Department","text","",false)+select("verified","Mock SIS status",{{"yes","Verified"},{"no","Not verified"}}),"Create user","form-grid"));
        Rows rows;for(const auto& [id,p]:d.users){
            Text actions=form1("set_active",hidden("id",n(id))+hidden("active",p->isActive()?"no":"yes"),p->isActive()?"Deactivate":"Activate","inline");
            actions+="<details><summary>Role and password</summary>"+form1("set_role",hidden("id",n(id))+select("role","New role",roleChoices,p->role()),"Change role")+form1("reset_password",hidden("id",n(id))+field("password","New password","password"),"Reset password")+"</details>";
            rows.push_back({n(id),esc(p->getFullName()),esc(p->getEmail()),esc(p->role()),badge(p->isActive()?"Active":"Inactive"),actions});
        }content+=panel("User accounts",table({"ID","Name","Email","Role","Status","Manage"},rows));
    }else if(page=="backups"){
        Choice files;for(const auto& name:app.admin.backups())files.push_back({name,name});
        content=panel("Backup and restore",form1("backup","","Create today's backup","inline")+(files.empty()?"":form1("restore",select("name","Select backup",files)+select("confirm","Restore confirmation",{{"no","Do not restore"},{"yes","Replace current data"}}),"Restore selected backup","form-grid")),"Daily local backups run while the server is on. Restore replaces current data.");
    }else if(page=="notifications"){
        Rows rows;for(auto it=d.notifications.rbegin();it!=d.notifications.rend();++it)if(it->owner==uid)rows.push_back({esc(it->at),esc(it->message)});
        content=panel("Notifications",table({"Time","Message"},rows));
    }else if(page=="profile"){
        content=panel("Change password",form1("change_password",field("old","Current password","password")+field("new","New password","password"),"Change password","form-grid"));
    }
    return layout(&user,page,content,csrf,message,error);
}
Text WebView::dashboardJSON(const std::vector<ZoneInfo>& zones){
    Text r="[";bool first=true;
    for(const auto& z:zones){if(!first)r+=",";first=false;r+="{\"zone\":\""+z.zone+"\",\"status\":\""+z.status+"\",\"nearest\":\""+z.nearest+"\",\"total\":"+n(z.total)+",\"occupied\":"+n(z.occupied)+",\"free\":"+n(z.free)+",\"reserved\":"+n(z.reserved)+",\"synced_occupied\":"+n(z.synced)+"}";}
    return r+"]";
}
}

"""Optional test harness only: sends actual HTTP requests to the C++ executable.
Runtime and all business logic are C++; this script needs Python standard library.
"""
from datetime import datetime
from html.parser import HTMLParser
from http.cookiejar import CookieJar
from pathlib import Path
from tempfile import TemporaryDirectory
from urllib.parse import urlencode
from urllib.request import build_opener, HTTPCookieProcessor, Request
from urllib.error import HTTPError
import base64
import json
import re
import socket
import subprocess
import time
import argparse

PHOTO="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAIAAACQkWg2AAAAGUlEQVR4nGNM6VnAQApgIkn1qIZRDUNKAwD58AGwiMtdawAAAABJRU5ErkJggg=="

class Parser(HTMLParser):
    def __init__(self):
        super().__init__()
        self.forms=[]; self.current=None; self.images=[]; self.options=[]
    def handle_starttag(self, tag, attrs):
        a=dict(attrs)
        if tag=="form": self.current={}
        elif tag=="input" and self.current is not None and a.get("name"):
            self.current[a["name"]]=a.get("value","")
        elif tag=="img":self.images.append(a)
        elif tag=="option":self.options.append(a.get("value",""))
    def handle_endtag(self,tag):
        if tag=="form" and self.current is not None:
            self.forms.append(self.current);self.current=None

class Client:
    def __init__(self,base):
        self.base=base
        self.opener=build_opener(HTTPCookieProcessor(CookieJar()))
    def request(self,path,fields=None):
        req=Request(self.base+path,data=urlencode(fields).encode() if fields is not None else None)
        try:
            with self.opener.open(req,timeout=5) as r:return r.status,r.read().decode()
        except HTTPError as e:return e.code,e.read().decode()
    def get(self,path):
        status,html=self.request(path)
        assert status==200,(path,status,html[:200])
        return html
    def action(self,path,action,fields=None,expected=None,index=0):
        parser=Parser();parser.feed(self.get(path))
        candidates=[f for f in parser.forms if f.get("action")==action]
        assert len(candidates)>index,(path,action)
        form=candidates[index].copy();form.update(fields or {})
        status,html=self.request(path,form)
        assert status==200,(status,html[:250],action)
        if expected is not None:assert expected in html,(expected,action,html[:500])
        return html
    def login(self,name):
        self.action("/login","login",{"email":name+"@campus.demo","password":"Campus123!"},"Parking overview")

def run(exe):
    root=Path(__file__).resolve().parents[1]
    with TemporaryDirectory() as tmp:
        with socket.socket() as s:
            s.bind(("127.0.0.1",0));port=s.getsockname()[1]
        base=f"http://127.0.0.1:{port}"
        db=Path(tmp)/"parking.txt"
        process=subprocess.Popen([str(exe.resolve()),"--port",str(port),"--data",str(db),"--assets",str(root/"static")],cwd=root,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        try:
            for _ in range(100):
                try:
                    if Client(base).request("/login")[0]==200:break
                except OSError:time.sleep(.1)
                if process.poll() is not None:raise RuntimeError(process.communicate())
            else:raise RuntimeError("C++ server did not start.")
            student,faculty,admin,guard,management,it=[Client(base) for _ in range(6)]
            for c,role in zip((student,faculty,admin,guard,management,it),("student","faculty","parking","security","management","it")):c.login(role)
            for client,paths in [
                (student,["dashboard","vehicles","permits","fines","notifications","profile"]),
                (faculty,["dashboard","vehicles","permits","fines","guests","notifications","profile"]),
                (admin,["dashboard","review","zones","reports","profile"]),
                (guard,["dashboard","gate","enforcement","guests","profile"]),
                (management,["dashboard","reports","profile"]),(it,["dashboard","users","backups","profile"])]:
                for path in paths:assert "<!doctype html>" in client.get("/"+path)
            assert student.request("/review")[0]==403
            assert management.request("/users")[0]==403
            assert Client(base).request("/api/zones")[0]==401
            assert student.request("/review",{"action":"review_permit","id":"none"})[0]==403
            parser=Parser();parser.feed(student.get("/vehicles"))
            status,html=student.request("/vehicles",{"csrf":parser.forms[0]["csrf"],"action":"set_fee","amount":"10"})
            assert status==200 and "Access denied" in html
            print("PASS HTTP-01 all role pages, login, RBAC and CSRF",flush=True)

            fields={"plate":"ABC-1234","make":"Toyota","model":"Corolla","color":"White","year":"2022"}
            student.action("/vehicles","register_vehicle",fields,"registered.")
            student.action("/vehicles","register_vehicle",dict(fields,plate="XYZ-5678"),"registered.")
            student.action("/vehicles","register_vehicle",dict(fields,plate="THIRD"),"Maximum limit")
            parser=Parser();parser.feed(student.get("/permits"))
            semester=next(s for s in parser.options if s.startswith(("Fall ","Spring ")))
            student.action("/permits","apply",{"plate":"ABC-1234","semester":semester},"submitted for review")
            admin.action("/review","review_permit",{"decision":"yes","comment":"Verified"},"Awaiting Payment")
            student.action("/permits","pay_permit",{"approved":"no"},"Payment declined")
            html=student.action("/permits","pay_permit",{"approved":"yes"},"Payment confirmed")
            qr=re.search(r'class="credential">([^<]+)</small>',html).group(1)
            parser=Parser();parser.feed(html)
            data=next(i["src"] for i in parser.images if i.get("class")=="qr")
            image=base64.b64decode(data.split(",",1)[1]);assert image[:2]==b"BM"
            # Independent QR matrix reference when ReportLab and Pillow are installed.
            try:
                from io import BytesIO
                from PIL import Image
                from reportlab.graphics.barcode.qrencoder import QRCode,QRAlphaNum,QRErrorCorrectLevel
                ref=QRCode(1,QRErrorCorrectLevel.L);ref.addData(QRAlphaNum(qr));ref.makeImpl(False,0)
                bmp=Image.open(BytesIO(image)).convert("L")
                matrix=[[bmp.getpixel(((x+4)*5+2,(y+4)*5+2))<128 for x in range(21)] for y in range(21)]
                expected=[[bool(ref.isDark(y,x)) for x in range(21)] for y in range(21)]
                assert matrix==expected,"QR matrix differs from reference"
                print("PASS QR-01 generated BMP matrix exactly matches independent QR encoder",flush=True)
            except ImportError:
                print("SKIP optional independent QR matrix comparison (requires Pillow and ReportLab)")
            student.action("/permits","apply",{"plate":"XYZ-5678","semester":semester},"one active permit")
            gate={"zone":"B","direction":"entry","method":"QR","credential":qr,"manual":"no"}
            guard.action("/gate","scan",dict(gate,zone="A"),"Wrong Zone")
            guard.action("/gate","scan",gate,"OPEN:")
            guard.action("/gate","confirm",{},"occupancy updated")
            for c in (student,admin,management):
                z=next(z for z in json.loads(c.get("/api/zones")) if z["zone"]=="B");assert z["occupied"]==1 and z["free"]==199
            guard.action("/gate","scan",dict(gate,method="Plate",credential="XYZ-5678"),"linked vehicle")
            guard.action("/gate","scan",dict(gate,direction="exit",method="Plate",credential="ABC-1234"),"OPEN:")
            guard.action("/gate","confirm",{},"occupancy updated")
            print("PASS HTTP-02 vehicles, permit review/payment retry, real QR, gate, shared dashboard",flush=True)

            today=datetime.now().strftime("%Y-%m-%d")
            faculty.action("/guests","issue_guest",{"name":"Omar Khaled","phone":"01012345678","plate":"GST-4040","visit_date":today,"department":"CS"},"SMS simulation recorded")
            guard.action("/gate","scan",{"zone":"V","direction":"entry","method":"Plate","credential":"GST-4040","manual":"no"},"OPEN:")
            guard.action("/gate","confirm",{},"occupancy updated")
            guard.action("/gate","manual_mode",{"zone":"B"},"Manual mode enabled")
            guard.action("/gate","scan",dict(gate,method="Plate",credential="ABC-1234"),"offline")
            guard.action("/gate","scan",dict(gate,method="Plate",credential="ABC-1234",manual="yes"),"OPEN:")
            guard.action("/gate","confirm",{},"pending reconciliation")
            guard.action("/gate","sync",{"zone":"B"},"1 manual events")
            guard.action("/gate","sync",{"zone":"B"},"0 manual events")
            guard.action("/enforcement","lookup",{"plate":"ABC-1234"},"Mariam Ali")
            for i in range(3):
                guard.action("/enforcement","violation",{"plate":"ABC-1234","kind":"Wrong Zone","timestamp":datetime.now().strftime("%Y-%m-%dT%H:%M"),"description":"Test evidence","photo":PHOTO},"250 EGP")
            assert "Suspended" in student.get("/permits")
            assert "Unpaid balance: 750 EGP" in student.get("/fines")
            student.action("/fines","appeal",{"reason":"Incorrect ticket"},"submitted")
            admin.action("/review","review_appeal",{"decision":"yes","comment":"Accepted"},"Appeal Accepted")
            assert "Active" in student.get("/permits")
            assert "Unpaid balance: 500 EGP" in student.get("/fines")
            student.action("/fines","pay_fine",{"approved":"yes"},"Unpaid balance: 250 EGP")
            print("PASS HTTP-03 guest, outage, evidence, suspension, appeal reinstatement, payment",flush=True)

            it.action("/users","create_user",{"name":"Test User","email":"test@campus.demo","phone":"010000","role":"Student","password":"Password123!","department":"CS","verified":"yes"},"created.")
            admin.action("/zones","set_fee",{"amount":"350"},"updated")
            it.action("/backups","backup",{},"Backup created")
            assert "Campus totals" in management.get("/reports")
            assert student.request("/static/style.css")[0]==200
            assert student.request("/static/app.js")[0]==200
            assert "Campus123!" not in db.read_text()
            print("PASS HTTP-04 admin account/fee/backup/reports, static assets, persisted password hash",flush=True)
        finally:
            process.terminate()
            try:process.wait(timeout=5)
            except subprocess.TimeoutExpired:process.kill();process.wait()
            if process.returncode not in (0,-15,1):print(f"Server termination code: {process.returncode}")

if __name__=="__main__":
    parser=argparse.ArgumentParser();parser.add_argument("--exe",type=Path,default=Path("campuspark"));args=parser.parse_args();run(args.exe)

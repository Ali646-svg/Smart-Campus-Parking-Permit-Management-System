# CampusPark — Phase 3 (C++ Web Edition)

**Smart Campus Parking & Permit Management System | Dina T10 | Fall 2026**

This is the C++ replacement for the earlier Python implementation. The browser interface is retained, but the HTTP server, MVC controller, models, service logic, persistence, QR encoding and acceptance tests are implemented in **C++17**. HTML/CSS/JavaScript provide the browser presentation. Python is **not required** to run the app; the optional standard unittest and HTTP verification harnesses are separate.

## 1. Run on Windows (Visual Studio Community 2022)

1. Install Visual Studio Community with the **Desktop development with C++** workload and Windows SDK.
2. Extract this ZIP. Open **CampusPark.sln** in Visual Studio.
3. Select **Debug | x64** or **Release | x64**.
4. Right-click the **CampusPark** project → **Set as Startup Project**.
5. Build the solution (Ctrl+Shift+B), then run without debugging (Ctrl+F5).
6. Keep the console window open; open **http://127.0.0.1:8000** in your browser.

The Windows implementation uses Windows Winsock and BCrypt, which are linked automatically by the project; no Python, Flask, Node.js, OpenSSL installation or external web-server package is required on Windows. The build copies the static assets next to the executable. Run from the project directory, or from the executable directory containing its copied `static` folder. Use `--port 8001` if the default port is busy.

**Visual Studio preparation:** the solution and both project files were generated with v143/x64 settings and their XML/source references validated. The actual Windows compiler run still needs to be performed on Windows; the Linux C++17 build and executed tests passed.

## 2. Run on Linux / macOS

Linux requires a C++17 compiler, make, and OpenSSL development headers/library (libcrypto). On Linux, from the extracted project folder:

```bash
make -j2
./campuspark
```

Alternatively use CMake (build configuration supplied):
```bash
cmake -S . -B cmake-build
cmake --build cmake-build
./cmake-build/campuspark
```

Mac requires OpenSSL development libraries discoverable by CMake. Only the Linux Make build was executed in the verification environment. The program binds to localhost and prints the web URL. Stop with Ctrl+C. Options:

```text
campuspark --port 8001 --data data/demo2.txt --assets static
```

The database is initialized automatically at `data/parking.txt`; no pre-existing sample records are required. Later runs retain saved records. Backups are stored in `data/backups/`. Use a separate database path for a clean demonstration.

## 3. Demo login

All seven demo accounts use **Campus123!**. Select a role on the login page or enter these emails.

| Role | Email |
|---|---|
| Student | student@campus.demo |
| Faculty/staff | faculty@campus.demo |
| Security officer | security@campus.demo |
| Parking administrator | parking@campus.demo |
| System administrator | it@campus.demo |
| University management | management@campus.demo |
| Second student | student2@campus.demo |

## 4. Demo walkthrough

1. Student → My vehicles → Register vehicle (ABC-1234, Toyota, Corolla, White, 2022). Register a second vehicle; a third is rejected.
2. Student → Permits → Apply for current semester. Parking admin → Review requests → Approve. Student → Permits → simulate a decline, then successful payment. An actual QR image and its payload are displayed.
3. Security → Gate simulator → scan QR payload or plate at B → Confirm passage. The dashboard updates. Try the second registered plate while the first is inside; it is denied. Exit and confirm.
4. Faculty → Guest passes → Issue today's guest pass for GST-4040. The pass works only at V until 23:59; SMS is simulated and recorded.
5. Security → Violations → look up ABC-1234; submit three wrong-zone violations with PNG/JPEG photo evidence. Student's permit becomes Suspended at 750 EGP. The student appeals one, the parking admin accepts, and the permit returns to Active if unexpired.
6. Security → Gate simulator → simulate outage, officer manual scan, confirm passage and restore/sync. Management → Reports. IT → User accounts and Backups.
7. For simultaneous dashboards use separate browser profiles/private windows.

Use synthetic data only. The simulated checkout never requests a card or sends money. The LPR/QR entry field represents the payload from a hardware scanner, not a live camera integration.

## 5. Test

### C++ tests (required, no Python)

Visual Studio: set **AcceptanceTests** as Startup Project, then Ctrl+F5. Restore CampusPark as Startup Project afterwards. Linux:

```bash
make test
```

The suite uses a fixed clock and temporary isolated databases: **17 Phase 2 acceptance cases + 13 regression cases = 30 tests**.

### Standard framework (optional bonus evidence)

All 17 original acceptance cases can be executed individually through Python's standard-library unittest adapter. Each invokes the compiled C++ test executable; the business logic and assertions remain native C++.

```bash
python -m unittest discover -s tests -p test_acceptance_framework.py -v
```

Build AcceptanceTests first. If the executable is in another location, set CAMPUSPARK_TEST_EXE to its full path. Visual Studio can also run the native suite directly. The CMake configuration registers all 30 tests separately with CTest (`ctest --test-dir cmake-build --output-on-failure`); the native Make build and unittest wrapper were executed here. CMake/CTest were not installed in this verification environment.

### Actual HTTP/web integration (optional verification harness)

Run on Linux with the compiled executable:
```bash
python tests/http_smoke.py --exe ./campuspark
```
Or from Windows with `--exe bin/x64/Debug/CampusPark.exe`. This test harness (not an application dependency) uses Python's standard library to send actual HTTP requests/cookies and process returned HTML. If Pillow and ReportLab are installed it also checks the C++ QR bitmap against an independent encoder. The executed results are in `docs/acceptance-result.txt` and `docs/http-test-result.txt`.

## 6. Project structure

```text
CampusPark.sln / CampusPark.vcxproj   Visual Studio web application
AcceptanceTests.vcxproj              Native C++ acceptance test project
include/Models.h                     14 original model classes + management
include/Repository.h                 Persistent state / transactional storage
include/Services.h                   Service APIs and external adapter contracts
include/View.h, Http.h, QR.h         View, controller, server, QR APIs
src/Models.cpp, Crypto.cpp           Domain methods and salted PBKDF2
src/Repository.cpp                   Quoted-text storage and backups
src/Accounts.cpp, Permits.cpp        FR1, FR2, FR4
src/Gate.cpp, Enforcement.cpp        FR3, FR5, FR6
src/Admin.cpp, Common.cpp            Admin, shared policies, application
src/View.cpp                         Role-specific HTML view generation
src/Controller.cpp                   GET/POST routing, sessions, RBAC, CSRF
src/HttpServer.cpp, main.cpp         Native local HTTP server / startup
src/QR.cpp                           Real QR Version 1-L bitmap generation
static/                              Responsive CSS and dashboard polling
tests/                               C++ acceptance tests and HTTP harness
docs/                                Refined editable UML, manual plan, test logs and PDF
```

## 7. Submission

The archive includes Git-ready source, design and test documents, and a verified local Git bundle. Clone it or initialize an empty repository from the extracted source:

```bash
git clone -b main Phase3_Dina_T10_CPP.git.bundle CampusParkCPP
cd CampusParkCPP
# Set the team's own empty GitHub repository:
git remote set-url origin https://github.com/YOUR-USERNAME/YOUR-REPO.git
git push -u origin main
```

The remote has not been published. Use your team's GitHub repository URL in the submission. No database, passwords entered by users, real photos, executables or build caches are committed.

## 8. Prototype limitations

- Actual external SIS, payment, SMS, LPR cameras, barrier and sensors are simulated; local text storage is intended for one server process.
- Default server is a local, sequential HTTP prototype on 127.0.0.1, not a production HTTPS service. It uses salted PBKDF2 hashes, CSRF/role checks, escaped HTML and header protections. Production TLS, scalability, uptime and disaster recovery are not proven.
- Machine local time is campus time. Set the host's time zone to Cairo when demonstrating date boundaries.
- Linux compiled and tested; Windows Visual Studio configuration is provided but actual MSVC execution is pending. Graphical rendering/mobile layout needs real browser sign-off; the tested HTTP flows are not a claim of graphical browser verification.

The final native suite was also executed under AddressSanitizer + UndefinedBehaviorSanitizer. All 30 passed with no reported address/undefined-behavior findings; LeakSanitizer could not run in the sandbox and is not claimed.

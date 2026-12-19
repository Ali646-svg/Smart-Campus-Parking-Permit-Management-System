# CampusPark Phase 3 - Team Work Division (4 members, equal shares)

**Project:** Smart Campus Parking & Permit Management System - C++ edition (`Phase3_Dina_T10_CPP`)
**Decision:** the work is divided equally between the four members. Every member owns one **vertical slice** (a feature area from the model through to its web page and its tests), plus one shared team task and a quarter of the report and presentation.

> Replace `Member 1..4` with the real names.

## 1. How "equal" was measured

Ownership was counted in source characters, because most lines in this project are long and a line count would mislead. The count covers `include/`, `src/`, `static/` and `tests/acceptance.cpp` (137,970 characters in total). Files that several slices share (`Models.*`, `Services.h`, `View.cpp`, `Controller.cpp`, `acceptance.cpp`) are split by line range (section 3), so each member's share is a real, bounded part of each file.

| Member | Slice | Characters owned | Share |
|---|---|---:|---:|
| Member 1 | Accounts, identity and home pages | 34,184 | 24.8% |
| Member 2 | Permits, guest passes and web sessions/styling | 33,350 | 24.2% |
| Member 3 | Gate, zones, QR and the HTTP server | 34,438 | 25.0% |
| Member 4 | Enforcement, administration and persistence | 35,998 | 26.1% |

The spread between the smallest and largest share is under 2 percentage points (about 2,600 characters). Member 2's manual-testing task (section 2) adds hands-on work that is not counted here.

## 2. The four slices

### Member 1 - Accounts, identity and home pages (FR1, UR1, NFR2, NFR4)
- **Code:** `src/Accounts.cpp`, `src/Crypto.cpp` (salted PBKDF2); the Person/Driver/Student/FacultyStaff/SecurityOfficer/ParkingAdmin/SystemAdmin/UniversityManagement/Vehicle classes in `Models.h/.cpp`; input validation helpers; `AccountService` in `Services.h`.
- **Web:** login page, navigation, dashboard, vehicles page and profile page in `View.cpp`; `register_vehicle`, `update_vehicle` and `change_password` actions in `Controller.cpp`.
- **Tests (`acceptance.cpp`):** test harness and fixture, AT-01, AT-02, REG-03, REG-04, REG-09.
- **Report/presentation:** Introduction, scope, stakeholders; MVC overview; FR1 and NFR2 explained and demonstrated.
- **Shared team task:** repository owner - GitHub repo, `.gitignore`, build files (`Makefile`, `CMakeLists.txt`, `.sln`), the README run instructions.

### Member 2 - Permits, guest passes and web sessions/styling (FR2, FR4, UR2, UR4, UR6-UR8)
- **Code:** `src/Permits.cpp`, `src/Common.cpp` (shared policies, semesters, Application wiring); Permit/GuestPermit/Payment/Semester in `Models.*`; `PermitService` in `Services.h`.
- **Web:** permits, guests, the permit request queue and the notifications page in `View.cpp`; permit and guest actions in `Controller.cpp`; the request router, sessions and CSRF handling (`Controller.cpp` lines 60-end); `static/style.css`.
- **Tests:** AT-03, AT-04, AT-07, AT-08, AT-14, REG-05, REG-06, REG-08.
- **Report/presentation:** FR2 and FR4 design, permit lifecycle (state diagram), the payment sequence.
- **Shared team task:** manual testing - runs `docs/Manual_Test_Plan.md` end to end in the browser and records results and screenshots.

### Member 3 - Gate, zones, QR and the HTTP server (FR3, FR6, UR3, UR8, NFR1, NFR3)
- **Code:** `src/Gate.cpp`, `src/QR.cpp`, `include/QR.h`, `src/HttpServer.cpp`, `include/Http.h`, `src/main.cpp`, `include/View.h`, `static/app.js`; ParkingZone/GateEvent/GateDecision/Denial/ZoneInfo in `Models.*`; `GateService` in `Services.h`.
- **Web:** gate simulator, zones page and the live dashboard JSON in `View.cpp`; scan/confirm/abandon/manual/sync and zone-configuration actions in `Controller.cpp`.
- **Tests:** AT-05, AT-06, AT-12, AT-13, AT-15, AT-16, REG-01, REG-11, REG-12, REG-13.
- **Report/presentation:** FR3 and FR6 design, the gate-rule checks, the gate sequence and activity diagrams, outage/manual mode, the server architecture.
- **Shared team task:** design document - keeps `docs/Design.md` and `Refined_MVC_Class_Diagram.drawio` consistent with the code, including the SOLID section.

### Member 4 - Enforcement, administration and persistence (FR5, UR5, UR9-UR13, UR15-UR18, NFR6)
- **Code:** `src/Enforcement.cpp`, `src/Admin.cpp`, `src/Repository.cpp`, `include/Repository.h`; Fine/Appeal/Notification in `Models.*`; `EnforcementService`, `AdminService` and `recordPayment` in `Services.h`.
- **Web:** enforcement, fines, appeal queue, fine records, reports, users and backups pages in `View.cpp`; violation, fine, appeal, user-management, fee and backup actions in `Controller.cpp`.
- **Tests:** AT-09, AT-10, AT-11, AT-17, REG-02, REG-07, REG-10.
- **Report/presentation:** FR5 design, the fine and appeal lifecycle, the suspension rule, data management (text storage and backups).
- **Shared team task:** final audit and delivery - runs the full test suite, updates `docs/Final_Audit.md`, assembles the final PDF and the submission archive.

## 3. Exact ownership of shared files (line ranges)

| File | Member 1 | Member 2 | Member 3 | Member 4 |
|---|---|---|---|---|
| `include/Models.h` | 1-114 | 115-137, 157-162, 182-end | 138-146, 173-181 | 147-156, 163-172 |
| `src/Models.cpp` | 1-40, 111-end | 41-63, 73-110 | 64-65 | 66-72 |
| `include/Services.h` | 1-50 | 51-60 | 61-70, 101-end | 71-100 |
| `src/View.cpp` | 1-83, 165-169 | 84-99, 128-132, 162-164 | 100-108, 137-146, 170-end | 109-127, 133-136, 147-161 |
| `src/Controller.cpp` | 1-32, 59 | 33-37, 60-end | 38-42, 49-51 | 43-48, 52-58 |
| `tests/acceptance.cpp` | harness (1-47), AT-01, AT-02, REG-03, REG-04, REG-09 | AT-03, AT-04, AT-07, AT-08, AT-14, REG-05, REG-06, REG-08 | AT-05, AT-06, AT-12, AT-13, AT-15, AT-16, REG-01, REG-11, REG-12, REG-13 | AT-09, AT-10, AT-11, AT-17, REG-02, REG-07, REG-10 |

Files owned whole: Member 1 `Accounts.cpp`, `Crypto.cpp`; Member 2 `Permits.cpp`, `Common.cpp`, `style.css`; Member 3 `Gate.cpp`, `QR.cpp`, `QR.h`, `HttpServer.cpp`, `Http.h`, `main.cpp`, `View.h`, `app.js`; Member 4 `Enforcement.cpp`, `Admin.cpp`, `Repository.cpp`, `Repository.h`.

Line ranges are measured on the delivered files. If a file changes before submission, re-check the boundaries.

## 4. Report and presentation (one quarter each)

| Part | Owner |
|---|---|
| Sections 1-3 (introduction, scope, stakeholders), MVC overview, FR1/NFR2 | Member 1 |
| FR2/FR4, permit state diagram, payment sequence, manual test results | Member 2 |
| FR3/FR6, gate rules, outage handling, server architecture, SOLID table | Member 3 |
| FR5, fine/appeal lifecycle, data management, automated test results, limitations | Member 4 |

In the presentation each member demos their own slice live for about the same time (suggested 4 minutes) and answers questions about their own files.

## 5. Git workflow (so the history shows equal contribution)

1. One shared GitHub repo, `main` protected; the repository owner (Member 1) adds the others as collaborators.
2. Each member works on their own branch: `member1-accounts`, `member2-permits`, `member3-gate`, `member4-enforcement`.
3. Commit only the files and ranges you own; make small commits with clear messages ("FR2: reject duplicate semester permit").
4. Merge into `main` through pull requests; each PR is reviewed by one teammate (review ring: 1 reviews 2, 2 reviews 3, 3 reviews 4, 4 reviews 1).
5. Do not edit another member's range without telling them in the PR. If a cross-slice change is needed, the owner makes it.

## 6. Interfaces between slices

- `AccountService`, `PermitService`, `GateService`, `EnforcementService` and `AdminService` in `Services.h` are the contracts; they all use the shared `Repository` (Member 4) and `Clock`.
- Permit status changes that fines cause (suspend/restore) are called by Member 4's code through the `Permit` methods owned by Member 2.
- Gate checks (Member 3) read permit state (Member 2) and vehicle presence (Member 1).
- Any change to a class declaration in `Models.h` needs a one-line heads-up to the other three members.

## 7. Questions each member should be able to answer

**Member 1:** Why is the password hash salted? What does `Driver::registerVehicle` enforce? How does role-based access decide which pages a user sees?
**Member 2:** What states can a permit be in and which transitions are legal? How does the one-permit-per-semester rule work? When does a guest pass expire and why?
**Member 3:** Which checks does the gate run and in what order? What happens during an outage (manual mode, sync)? Why are entries a reserve-then-confirm step?
**Member 4:** When is a permit suspended and when is it restored? What is the appeal window and who decides? How does a backup/restore work and what does it protect against?

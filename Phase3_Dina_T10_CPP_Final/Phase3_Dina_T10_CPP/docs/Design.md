# Phase 3 refined design — C++ Web Edition

## Source baseline

Course brief Phase 3 (page 5), Phase 1 Sections 5–7 (UR1–18, FR1–6, NFR1–6), and Phase 2 Sections 8–14 (UC01–23, AT-01–17, class/sequence/activity/state diagrams). The Phase 2 rules and documented Phase 2 conflict resolution remain authoritative. The new implementation changes the language, not the business domain.

## Architecture

```mermaid
flowchart LR
    B[Browser HTML CSS JS] --> H[HttpServer C++]
    H --> C[WebController]
    C --> V[WebView]
    V --> B
    C --> S[Account Permit Gate Enforcement Admin services]
    S --> M[Domain Models]
    S --> R[Repository]
    R --> D[(Local text storage and backups)]
    S --> I[SISGateway and PaymentGateway]
    I --> A[Mock adapters]
```

- Model is C++ domain classes, policy services and data repository. Services alone perform mutations; repository makes a deep copy, applies validated changes under a mutex, and atomically replaces the data file. A failure discards the copy.
- View produces escaped HTML with CSS + JS presentation. Polling reads a shared JSON endpoint per second; model data is not mutated in views.
- Controller parses forms, sessions, cookies, CSRF and dispatches to authenticated services. External integration is injected into services via abstract interfaces. The HTTP server binds only to 127.0.0.1, handles bounded requests and closes each connection.
- Storage uses quoted typed records (schema CAMPUSPARK_V1), not the previous Python JSON format. Text fields are escaped, photos are bounded base64, and every related entity ID is persisted. A daily backup is generated while the app is running. Use a fresh data path for C++; no automatic migration is provided.

### Class mapping (all 14 original classes)

Phase 2 Section 11's prose says 13, but the editable class diagram contains 14 unique domain classes (enumerations are not counted). All 14 are implemented, plus UniversityManagement. The unchanged Phase 2 source is preserved. The refined editable UML is in `Refined_MVC_Class_Diagram.drawio`: MVC architecture, role hierarchy and domain record relationships. Diagram XML structure, endpoint IDs and page bounds were checked; the editor was not available for a graphical rendering inspection.
| Phase 2 class | C++ refinement |
|---|---|
| Person (abstract) | private ID, full name/contact, hashed password, active/verified flag; virtual role, permissions and clone |
| Driver (abstract) | maxVehicle = 2; virtual getAllowedZone(); parent of Student and FacultyStaff |
| Student | Zone B; institutional student ID maps to Person ID |
| FacultyStaff | Zone A; department, host permission, employee ID |
| SecurityOfficer | Badge ID, enforcement/gate and guest permissions |
| ParkingAdmin | Permit/appeal review, zone configuration and reports |
| SystemAdmin | Account management, activation, role/password change and backups |
| Vehicle | plate, make, model, colour, year and owner ID; updateVehicleInfo |
| Permit | owner/plate/zone, semester dates, QR, fee and state methods |
| GuestPermit | extends Permit, overrides validity/expiry, guest and host details |
| ParkingZone | capacity, occupancy, mode, checked entry and exit |
| Fine | evidence, fixed amount, issue date, vehicle/owner/officer, transitions |
| Payment | ID, simulated gateway ref, amount/purpose/status |
| Appeal | fine and owner references, reason/dates/comment, resolve |
| UniversityManagement (additional) | read-only dashboard and reports role |

### OOP and SOLID

- Encapsulation: Person fields/password are private; password operations are methods. Permit/Fine/Appeal/Zone methods restrict valid transitions; serializable record fields remain straightforward for teaching and storage. Services enforce all cross-entity changes.
- Abstraction: Person/Driver and gateway contracts are abstract; WebView and controller do not implement business rules.
- Inheritance/polymorphism: Student and FacultyStaff determine assigned zone via getAllowedZone; role permissions override; GuestPermit specializes time validity.
- SRP: separate domain, repository, services, controller, view/server. ISP: separate small SIS and Payment interfaces. OCP: new roles/adapters can implement the existing interfaces. LSP: derived roles and GuestPermit satisfy their contracts. DIP: composition root injects clock, repository and adapter references.
- Supporting records (GateEvent, Notification, ZoneInfo, State) are not substitutes for the original classes.

## Traceability

| FR | Services / files | Behavior | Acceptance IDs |
|---|---|---|---|
| FR1 | Accounts.cpp, Gate.cpp | SIS verification, required vehicle data, unique plate, max two, ownership, only one inside/reserved | AT-01,02,13 |
| FR2 | Permits.cpp, Common.cpp, QR.cpp | Role zone, semester, Zone B FCFS, approval then payment/decline/retry, unique permit and QR, renewal | AT-03,04,14 |
| FR3 | Gate.cpp, View.cpp, app.js | total/occupied/free, reserves before passage, nearest open, manual counts, shared dashboard | AT-05,06,15,16 |
| FR4 | Permits.cpp, Models.cpp, Gate.cpp | host/security guest pass, Zone V, expire 23:59, SMS outbox, duplicate handling | AT-07,08 |
| FR5 | Enforcement.cpp, Common.cpp | lookup, photo evidence, fixed EGP rates, payment, appeal deadline, two suspension thresholds, recovery | AT-09,10,11,17 |
| FR6 | Gate.cpp | QR/plate entry+exit, denial reasons, reservations, replay-safe confirmation, manual reconciliation | AT-12,13,15,16 |

Use cases UC01/02 register/update; UC03 apply/renew; UC04 availability; UC05/06/07 fines/payment/appeal; UC08 guest; UC09/10 entry/exit; UC11 add/configure/close/delete empty zone; UC12 permit review; UC13 fee settings+fixed policy; UC14 appeal/cancel fine; UC15 reports; UC16 lookup; UC17 violation; UC18 user/role; UC19 backup/restore; UC20 manual; UC21 notifications; UC22 SIS; UC23 suspension.

## Policies and assumptions

- Phase 2 approval-before-payment, status Pending → Awaiting Payment → Active; decline stays Awaiting Payment. Rejected/cancelled/expired requests release Zone B quota. Suspended permits reserve the semester slot, preventing duplicate bypass.
- Fall Sep 1–Jan 31; Spring Feb 1–Aug 31; current/next semester requests; paid future permits cannot enter early. One same-semester live permit/request. Once issued, a permit QR refers to its selected vehicle; plate scan can identify either registered vehicle when neither is already inside.
- Demo capacities A=100, B=200, V=40; nearest distances AB=400, AV=700, BV=900 meters. Nearest alternative is informational, not permission to enter a wrong zone.
- Permit fee 300 EGP configurable for future requests. Fines fixed per Phase 1: wrong zone 250, expired permit 350, restricted lane 500. Three unpaid or at least 1000 EGP suspends; appealed fines still count. Day 14 inclusive; acceptance/payment restores if unexpired and both thresholds cleared.
- Guest pass for V only, date-specific, expiry at 23:59:00; duplicate plate/date returns prior pass. Registered plates cannot use guest passes to bypass policy. SMS stored as a simulation record.
- Actual gate opens simulated: validate then reserve for 90 seconds; passage confirmation changes occupancy once. Exit permitted for recorded vehicles even if permit expired. Manual cached-mode queue reconciles once in event order. No real disconnected controller.
- Evidence bounded to 1 MB, base64 image validated for PNG signature, chunk structure/checksum and size; JPEG signature/end-marker sanity. It is not a full image decoder. Unknown plate recorded flag-only; no owner liability. Reminders within 7 days.
- Password hashing uses PBKDF2-HMAC-SHA256, random salts, 310,000 rounds via BCrypt (Windows) or OpenSSL (Linux). No card fields. Session cookie HttpOnly/SameSite Strict and CSRF protection; loopback-only HTTP. Not a production security audit.
- Explicit fixed fine rates override ambiguous setFine operation in UML. Only predefined A/B/V zones, safe deletion only when closed, empty and no live credentials. Account role changes blocked if driver records exist.
- C++ uses local machine time as campus time. Set Windows/Linux timezone to Cairo before demonstration.
- QR version 1-L alphanumeric, mask 0, Reed-Solomon correction, 4-module quiet zone; QR- plus 16 hex characters. Generated 145px BMP checked against independent encoder. Actual camera decoding remains outside simulated gate.
- Data schema changed to quoted text so Windows runtime needs no JSON library. Repo keeps one process owning a data file; in-process transactional lock protects simultaneous service calls.

## NFR status

| NFR | Implemented/tested | Limitations |
|---|---|---|
| NFR1 | 2-second gate/5-second counts tested locally; JS polls one second | No browser/hardware timing under load |
| NFR2 | salted hash, roles/ownership, CSRF, bounded request, no card data, localhost binding | No HTTPS listener or production hardening |
| NFR3 | manual queue and idempotent sync | 99.5% availability and real disconnected hardware not measured |
| NFR4 | same responsive HTML/CSS layout and labeled forms | actual visual/mobile usability test remains |
| NFR5 | concurrent final-space service test, serialized transactions | single sequential HTTP server, no 2,000 users/10,000 vehicle load test |
| NFR6 | reload + daily backup while running + restore | production offsite backups/24h RPO not proven |

Design, acceptance plan and execution evidence refer only to the C++ implementation. Visual Studio solution/project files are prepared but actual MSVC build is unverified; native GCC compiled/executed. No remote GitHub publishing performed.

# Final pre-submission audit — 19 December 2026

Reviewed the original course rubric, Phase 1 requirements, Phase 2 document and four editable diagram sources. The implementation uses C++17 with a native local web server; browser assets are HTML/CSS/JS.

| Course criterion | Evidence / status |
|---|---|
| MVC and OOP (20 points) | 14 unique original domain classes, plus UniversityManagement; abstract classes, inheritance, virtual overrides, private Person data; C++ MVC with separate services and adapters. Editable refined diagram provided. |
| Core feature execution (15 points) | FR1–FR6 mapped to Section 10 acceptance IDs in Design.md and the report; all 17 C++ acceptance tests pass. External systems simulated. |
| Data management (5 points) | Local typed record file, atomic replacement, reload, backup/restore. REG-02 and REG-13 cover persistence. |
| Manual testing | Detailed 17-case procedure and direct operator HTTP inspection of actual executable; graphical desktop/mobile browser sign-off still pending. |
| Automated testing bonus (+10 points) | All 17 Section 10 cases pass both native C++ suite and standard-library unittest orchestration, including Phase 2's automation candidates AT-02, AT-10, AT-12. 13 additional C++ regressions, four live HTTP scenarios, one independent QR comparison pass. |
| Code quality (10 points) | C++17 separate headers and sources, SOLID decomposition, build logs, clean compiler diagnostics, ASan/UBSan pass from prior C++ run; leak detection unavailable. |
| Phase 1 PDF | Unchanged original supplied in submission package. |
| Phase 2 PDF + diagrams source | Unchanged original PDF and four editable .drawio files supplied. |
| Phase 3 code + GitHub repository | C++ source + local Git bundle supplied. **Actual remote GitHub URL and push remain required.** |

Class count correction: the original Phase 2 prose says 13, but the diagram contains 14 unique classes (Person, Driver, Student, FacultyStaff, SecurityOfficer, ParkingAdmin, SystemAdmin, Vehicle, Permit, GuestPermit, ParkingZone, Fine, Payment, Appeal). Enumerations and supporting records do not count. Phase 2 was not changed.

Build and execution were repeated from the supplied C++ project on Linux: make with -std=c++17 -Wall -Wextra -Wpedantic, 30/30 native, 17/17 standard unittest, four HTTP flows, independent QR comparison. CTest registrations are provided but CMake/CTest and MSVC were not available to execute here. The refined Draw.io XML was structurally validated, not graphically rendered.

Before submitting: build and run CampusPark.sln on Windows, perform the browser walkthrough in README.md, record human manual checks; push the repository to the team's GitHub and submit its actual URL. No grade is guaranteed; production NFRs and hardware integration are not claimed.

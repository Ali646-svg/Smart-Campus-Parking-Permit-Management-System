# Phase 3 C++ manual acceptance checklist and executed evidence

Basis: Phase 2 Section 10 AT-01–AT-17. Use isolated database files and demo roles. The native C++ executable has automated black-box service fixtures with a controlled clock and synthetic baseline occupancy; the manual browser procedure below mirrors those fixtures. All 17 C++ acceptance cases and 13 regression cases passed. The standard unittest framework adapter independently executed and passed all 17 native acceptance cases again (framework-test-result.txt). Four actual HTTP integration scenarios and an independent QR-matrix comparison also passed. The graphical desktop/mobile browser run remains pending; this is not a fabricated human sign-off.

| ID / FR | Manual setup and actions | Expected / observed automated result | Result |
|---|---|---|---|
| AT-01 / FR1 | Student logged in, register ABC-1234 Toyota Corolla White 2022 and XYZ-5678 Hyundai Elantra Black 2021. | Both saved, linked to student, 2 records. | PASS |
| AT-02 / FR1 | First student has both cars. Second student attempts missing model then same plate ABC-1234; first attempts third car. | Missing field, duplicate and two-vehicle errors; no invalid record persisted. | PASS |
| AT-03 / FR2 | Faculty and student each registered one car. Apply for current semester, admin approves, simulate success. | Zone A/B, unique IDs and QR payloads, Active, expiry Jan 31 in fixture, notifications, no card fields. QR BMP also verified in HTTP HTML. | PASS |
| AT-04 / FR2 | Student has active permit and two vehicles; submit same semester. Advance prior-permit fixture to Feb 1 and renew expired permit. | Duplicate rejected; renewed after approve/pay, Active until Aug 31. | PASS |
| AT-05 / FR3 | Zone B total 200, baseline occupied 150; admit authorized plate, verify dashboard, exit. | 151 / 49 then 150 / 50 in under 5s backend; all HTTP dashboard roles get same counts. | PASS |
| AT-06 / FR3 | Set B baseline 199/200; A and V have space; admit one. | B Full, 200/0; A recommended (400 m vs 900 m), eligibility still applies. | PASS |
| AT-07 / FR4 | Staff host enters Omar Khaled, 01012345678, GST-4040, today, Computer Science. Try A then V. | Wrong Zone at A; active guest permit opens V; one simulated SMS. | PASS |
| AT-08 / FR4 | Guest valid 23:58; advance clock to 23:59, scan again. | Expired and closed with Expired Guest Pass. | PASS |
| AT-09 / FR5 | Look up existing plates with appropriate fixtures; officer enters type/time/description/photo for 3 violations. | Owner and status shown; 250, 350, 500 EGP and retained photo; notices. | PASS |
| AT-10 / FR5 | Active users: issue 3 wrong-zone fines to one, 2 restricted-lane fines to another. | 3/750 and 2/1000 separately suspend, notices; OR threshold works. | PASS |
| AT-11 / FR5 | A owes 250; B/C owe 350. A pays, B appeals (accept), C appeals (reject). | Paid, Cancelled, Unpaid; balances 0, 0, 350; notices. | PASS |
| AT-12 / FR6 | Faculty Active A; scan QR, confirm; exit; scan plate, confirm. | Both open <2s; one record / space per confirmed entry. | PASS |
| AT-13 / FR6 | Test expired, suspended, wrong-zone, second linked vehicle, full. | Closed with distinct reason in <2s, no occupancy change on denial. | PASS |
| AT-14 / FR2 | Submit A and B, reject A, approve B; decline then success. | A Rejected (no payment possible); B Awaiting Payment then Active, one QR. | PASS |
| AT-15 / FR6 | B 190 occupied / 10 free with tracked car; separately QR and plate exit, repeat confirmation. | 189 / 11 <5s; replay cannot change count. | PASS |
| AT-16 / FR6 | Unreadable plate, then outage; authorized officer uses manual mode and confirms; restore and sync twice. | One queued event reconciles once per trial; corrected counts. | PASS |
| AT-17 / FR5 | 3 x 250 suspended account; appeal day 14, accept; separate day 15 attempt. | Timely accepted, 2/500 left, Active unexpired; late appeal rejected. | PASS |

## Additional execution evidence

- Native C++ regression suite covers the last-space race, abandoned/expired reservations, persistence after restart and restore, RBAC/ownership, SIS and photo validation, first-come quota, date boundaries, account/password, unknown plate/reminder, zone lifecycle, guest bypass and rich persisted data. See acceptance-result.txt.
- Actual C++-server HTTP harness exercises all six role views, CSRF/authorization, vehicle registration, permit approve/decline/retry, QR and gate operations, shared dashboard, guest/manual fallback, photo submission, suspension/reinstatement, fine payment, account creation and backup. QR-01 compares the actual rendered BMP matrix to an independent QR encoder.
- JavaScript syntax was checked with Node. Linux GCC build was executed with warnings enabled. Visual Studio project XML/source references have been validated; actual MSVC build pending.
- For a human browser sign-off, run CampusPark.sln from Visual Studio, open localhost, and perform the walkthrough and AT table with independent fixtures. Confirm visible QR, upload display, live count, desktop/mobile layout, and error messages. Record tester/time and results. Do not report production load, uptime or HTTPS as verified.

## Manual HTTP inspection and sanitizer

- The final review repeated direct operator curl requests against the normal C++ executable, confirming sign-in HTML, authenticated dashboard with A/B/V, student-admin route HTTP 403, and manual vehicle registration success with quota 1/2. The exact output is in manual-http-observations.txt.
- AddressSanitizer and UndefinedBehaviorSanitizer executed all 30 native tests successfully (sanitizer-result.txt). LeakSanitizer could not run under the environment's ptrace restrictions and was disabled; no comprehensive leak-test result is claimed.

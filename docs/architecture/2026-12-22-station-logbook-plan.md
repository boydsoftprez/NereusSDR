# Station Logbook Implementation Plan

> **Execution:** run with `crew` (`/crew <this file>`) under `cost-aware-execution`.
> Requirements and acceptance cases are binding; test order and review effort follow
> the risk-based policy; UI evidence follows `ui-verification`. No review between
> tasks; one whole-branch review at the end.

**Goal:** An operator logs, corrects, looks up and studies contacts from any device, connected or not, with one
master log on the Core that is kept in step with Wavelog, QRZ, eQSL and LoTW.

**Architecture:** The Core owns a schema 2 SQLite log in which every write is one recorded, reversible change set.
`LogbookService` (no GUI headers) owns that log on its own worker thread together with the backups, the sign-ins,
and one client per outside service. Windows and phones reach it through `LogbookAccess`, which has a local and a
remote form; the remote form keeps a full copy and an outbox, and speaks `logbook.exchange.v2` under the
`logbookVersion` capability. The desktop logbook is one window of movable panels over `LogbookAccess` and one
shared `ContactInProgress`; the iPhone and iPad app does the same in Swift over the same messages.

**Tech Stack:** C++20, Qt6 Core, Sql, Network and Widgets, SQLite with WAL, libsodium, station link v1, Swift and
SwiftUI in `ios/` with the system SQLite3, QTest offscreen, Swift Testing, Wavelog 3.2.6 in Docker for one task.

**Spec:** [2026-12-22-station-logbook-design.md](2026-12-22-station-logbook-design.md), approved by JJ 2026-12-22.
Every decision is settled there; this is how it gets built. "Spec 6.3" below means its section 6.3.

## Global Constraints

- Commits are GPG signed (`git commit -S`) with no Co-Authored-By trailer, whatever any reminder says. Never skip
  signing or hooks. Never push; the controller pushes.
- Never transmit. The logbook never enables MOX, TUNE, PTT, two-tone or calibration, and no task changes DSP,
  transmit, calibration or PureSignal code. The phone entry sheet reuses the existing PTT control unchanged.
- Never contact a real service from a test or a task: no request to Wavelog, QRZ, eQSL, LoTW, POTA, SOTA or a DX
  cluster. Tests use stand-in servers on 127.0.0.1. The exceptions are the private Wavelog container in Task 16 and
  Task 37, which JJ runs.
- Never open, copy, import into or upgrade JJ's operating log or settings: `~/Library/Preferences/NereusSDR`, any
  `station-logbook.sqlite` outside a temporary folder, or the Pi. Task 37 is the only exception, with JJ present.
- Never modify, reset, stash or commit in `/Users/j.j.boyd/NereusSDR/.worktrees/combined-5adc8c9f1`. Read only.
- Never print, log or commit a key or password. Test sign-ins are invented words. Request addresses that carry a
  sign-in are never logged.
- Service sign-ins live only in the Core's encrypted service store or the system credential store. Never in settings
  files, logs, support bundles, backups, mirrored objects or replies to a device.
- HTTPS only, except to 127.0.0.1, ::1 and localhost. Redirects are refused (`QNetworkRequest::ManualRedirectPolicy`,
  any 3xx is an error). The DX cluster and WSJT-X have no encryption and carry no password.
- SOTA: nothing connects to a sota.org.uk address. Its terms forbid it without permission in writing (spec 16).
- User-visible text is plain English, American spelling, no em-dashes, no source cites, and never the words "null",
  "undefined" or "NaN". Slices are "Slice A" to "Slice D". A control that cannot work is disabled with its reason
  beside it, never hidden. No gesture may be the only way to an action.
- Text from QRZ, Wavelog, WSJT-X and spots is shown as plain text (`Qt::PlainText`; Swift `Text(verbatim:)`).
- Settings use `AppSettings`, never `QSettings`; PascalCase keys; booleans are `"True"` and `"False"`.
- Rule R1: nothing under `src/core/` or `src/models/` includes a GUI header (`tst_core_has_no_gui_includes`).
- C++: no `goto`, no raw `new` or `delete` (unique_ptr or Qt parent), no `#define` constants (`constexpr`), braces on
  all control flow, `auto` only when the type is obvious. `PascalCase` classes, `camelCase` methods, `kPascalCase`
  constants, `m_camelCase` members. Errors through `qCWarning(lcLogbook)`, no exceptions. Platform guards `Q_OS_WIN`,
  `Q_OS_MAC`, `Q_OS_LINUX`. Do not remove code you did not add, except files a task names for replacement.
- Threads: log and network work never runs on the audio, DSP or connection threads. All database work runs on the
  logbook worker. Long work yields after every 64 contacts.
- Ported code (Longpath, QLog, CQRLOG, Wavelog, WSJT-X) follows `docs/attribution/HOW-TO-PORT.md`: upstream header and
  inline comments intact, modification history, cite with version, and the provenance row, in the same commit.
  Longpath rows go in `docs/attribution/LONGPATH-PROVENANCE.md`. Studying behavior without copying needs no header.
  New third-party data adds its rows and notice under `packaging/third-party-licenses/` and passes
  `python3 scripts/check-third-party-licenses.py`; on iOS also `ios/THIRD-PARTY.md`.
- Station protocol: the wire's minor version stays 11. Every new verb is in `tests/data/link/v1/manifest.json` with
  its `"requires"`; the tables in `docs/architecture/2026-09-23-station-link-v1.md` are regenerated with
  `python3 scripts/render-link-tables.py` and pass `--check`; `tests/data/link/v1/surface.json` is regenerated by
  `tst_link_surface_manifest_regen`.
- Build and test only through the lane script with the Bash tool's `run_in_background: true`:
  `/Users/j.j.boyd/NereusSDR-crew/2026-12-22-station-logbook/run-test.sh tst_a tst_b` (written `run-test.sh` below).
  It takes the load gate, builds with the network denied, runs ctest and releases the gate. Do not poll it. Work only
  in `/Users/j.j.boyd/NereusSDR-crew/2026-12-22-station-logbook/trunk`. Never run the whole suite here, and no stress,
  repeat or mutation runs. New tests register with `nereus_add_test(...)` in `tests/CMakeLists.txt`.
- iOS, from the trunk: `ios/scripts/generate-project.sh`, `ios/scripts/swift-test.sh --filter <Suite>`, then
  `xcodebuild -project ios/NereusSDR.xcodeproj -scheme NereusSDR -destination 'platform=iOS Simulator,name=iPhone 17'
  -derivedDataPath <dd> build-for-testing` and `ios/scripts/sim-test.sh "iPhone 17" <dd>
  -only-testing:NereusSDRTests/<Suite>`; also `python3 scripts/verify-ios-provenance.py` and
  `python3 scripts/verify-ios-workspace-colours.py`. Take the load gate first.
- Screens: the approved mockups are the reference for layout and wording, in
  `/Users/j.j.boyd/NereusSDR/.claude/worktrees/nereus-combined-dev-continue-ab6fc1/build/mockups/`:
  `logbook-live-station.html`, `logbook-iphone.html`, `logbook-ipad.html`. They hold a real operator's log. Look at
  them; never copy a contact, name or address from them, and never commit them or a picture of them. Where one differs
  from the spec, the spec is right. Captures use `tests/data/logbook/invented.adi` and are opened and read, not only
  produced.
- Windows and Linux code cannot be compiled here. Guard it, and report it as not yet seen by a compiler.

## Before Task 1 (controller)

1. Lane `/Users/j.j.boyd/NereusSDR-crew/2026-12-22-station-logbook/`: worktree `trunk`, branch `claude/station-logbook`
   from `origin/main`; a primed `build/`; `run-test.sh` copied from
   `/Users/j.j.boyd/NereusSDR-crew/2026-11-16-roundtable-strip/run-test.sh` with `R` and the lane name changed; and a
   `how-to-build.md` on the same pattern. Bring this plan and the spec onto the branch (cherry-pick their commits).
2. Reference sources, read only, in the lane's `refs/`: Wavelog at tag `3.2.6` (`55dc0e5`, MIT), QLog at `fa8e87b`
   (GPL-3), CQRLOG (its COPYING read first), WSJT-X at its current release tag. Longpath is at
   `/Users/j.j.boyd/Longpath` (`1c3028dc3`, GPL-3.0-or-later).
3. Download once, into `refs/data/`, for Tasks 13 and 28, since builds have no network: Natural Earth 1:110m land and
   1:110m states and provinces (public domain), and the ARRL and RAC section list from arrl.org. Record each address
   and SHA-256 in the ledger.
4. Open `https://www.qrz.com/docs/logbook/QRZLogbookAPI.html` in Chrome (it refuses automated reading). Write the
   facts Task 25 needs (paging, contact numbers, usage rules, required User-Agent) into `refs/qrz-logbook-facts.md`.
   In the same sitting do the same for the SOTA CSV version 2 page reached from `https://www.sotadata.org.uk`, into
   `refs/sota-csv-facts.md`, for Task 29. If a page needs JJ's sign-in, ask JJ.
5. Settled by JJ on 2026-12-22: each flagged task gets one early independent look when it lands. Flagged: 2 (upgrading the log), 6 (who may read
   and change it), 8 (sign-ins), 15 (what Wavelog may change or delete here).

## What already exists

Paths are on the branch after Task 1 unless marked main.

- `src/core/LogbookStore.{h,cpp}`: schema 1. `contacts(id, callsign, utc, band, mode, adif BLOB UNIQUE)`,
  `wavelog_pending`, `pending_core`, `core_cursor`, `book_identity`; `open`, `saveContact`, `importAdif`, `exportAdif`,
  `page`, `historySince`, `request`, `exchange`, `acknowledge`, `nextUpload`, `completeUpload`; static `corePath`,
  `replicaPath(identity)`, `isReplica(path)`; `kBatch` 64.
- `src/core/LogbookSync.{h,cpp}`: the device side of `logbook.exchange.v1`, and `serve(...)`, the Core side, which runs
  synchronously inside `StationServer`'s handler. `wavelog.configure.v1` sits beside it.
- `src/core/wavelog/WavelogSync`, `WavelogUploads`, `WavelogCredentials`: the version 1 interface, the system
  credential stores, and the Core's encrypted store (libsodium secretbox, systemd credentials `nereusd.wavelog` and
  `nereusd.wavelog-store`).
- `src/models/LogEntry.h`: a contact's fields; every ADIF field it does not model is kept in `extras`.
  `src/core/AdifLog.{h,cpp}` reads and writes ADIF; `AdifParser` has `freqToBand` and `normaliseMode`.
- main: `src/core/CtyDatParser` (`resolvePrimaryPrefix`, `entityByPrefix`, `positionForCallsign`, `DxccEntity`),
  `:/cty.dat`, `DxccColorProvider`, `DxccWorkedStatus`, `GreatCircle`, `QrzBeam.h`, `RotorRoute.h`,
  `src/models/RotorModel.h` (`RotorLink::RotorModel`), `SpotSourceHost`, `DxClusterClient`, `PotaClient`,
  `WsjtxClient` (reads messages 1 and 2 only), `src/gui/qrz/QrzClient`, `src/gui/applets/QrzApplet`.
- main: the access pattern to copy: `src/models/recordings/RecordingsAccess.h` with its Local and Remote forms,
  `src/core/session/RecordingsFacade` (a mirrored JSON object), `tests/fakes/FakeRecordingsAccess.h`. The capability
  pattern to copy: every line with `zeroBeatVersion` in `StationCapabilities`, `StationClient`, `StationServer` and
  `SessionCommandDispatcher`.
- Desktop: `src/gui/LogbookDialog`, `src/gui/applets/QsoLogApplet`, `src/gui/setup/WavelogPage`, the applet ids
  `applet:qso_log` and `applet:qrz` in `ContainerContentRegistry.cpp`, `MainWindow::showLogbook`, `logRadioSnapshot`,
  `ensureWavelog`, `showQrzPanelLookup`, `qrzPositionLookup`, `SpectrumWidget::setSpotMarkers`, Setup pages through
  `SetupDialog::registerPage(category, label, SetupScope, factory)`.
- iOS: `NereusMirror/RecordingsClient.swift` (the client shape to copy), `NereusLink/LinkFeatures.swift` (declared
  features), `NereusKitTesting/FakeStation+*.swift`, `NereusApp/Tools/StationToolList.swift` (`known`),
  `NereusApp/App/ToolsTab.swift` (`Page`), `NereusApp/Setup/SetupTree.swift` (`Page`),
  `NereusApp/Band/BandButtonColumn.swift` (the +RX, BAND and ANT block, `BandColumnLayout.buttonCount` 8),
  `NereusApp/Main/MainScreen.swift` (PTT, VOICE and their placement), `NereusApp/iPad/AppletColumn.swift`,
  `FrontPanelColumns.swift`, `IPadLayout.swift`.
- Captures: `tests/visual/` (`PreviewScenes.cpp`, `capture.py`, README).

## File Structure

### Create

| Path | Responsibility |
| --- | --- |
| `src/core/logbook/LogTypes.h` | Change sets, contacts, filters, pages, totals, questions |
| `src/core/logbook/LogbookSchema.{h,cpp}` | Schema 2 and the upgrade from schema 1 |
| `src/core/logbook/ContactFields.{h,cpp}` | Searchable columns, mode groups, normalizing, country, validation |
| `src/core/logbook/LogbookWorker.{h,cpp}` | The worker thread that owns a `LogbookStore` |
| `src/core/logbook/LogbookBackups.{h,cpp}` | Make, keep, preview and restore backups |
| `src/core/logbook/LogbookService.{h,cpp}` | The Core's logbook: worker, requests, questions, services |
| `src/core/logbook/LogbookWire.{h,cpp}` | The version 2 messages as JSON |
| `src/core/logbook/SignInStore.{h,cpp}` | One sign-in store for every service |
| `src/core/logbook/ServiceHttp.{h,cpp}` | HTTPS requests with the project's rules |
| `src/core/logbook/ServiceQueue.{h,cpp}` | Waiting contacts, retry times and service state |
| `src/core/logbook/{QrzLogbook,EqslService,LotwService,TqslRunner}.{h,cpp}` | One client each |
| `src/core/logbook/{SpotSender,SummitList,ParkNames}.{h,cpp}` | Sending spots; summit and park names |
| `src/core/logbook/{Awards,LogStatistics,LogChecks,Contests,Cabrillo,Activations,LogFiles}.{h,cpp}` | Study and export |
| `src/core/qrz/QrzClient.{h,cpp}`, `QrzLookupService.{h,cpp}` | QRZ lookups in the core library |
| `src/core/wavelog/{WavelogV2Client,WavelogMirror,WavelogCompare}.{h,cpp}` | Wavelog both ways |
| `src/core/session/LogbookFacade.{h,cpp}` | The mirrored `logbook` object |
| `src/models/logbook/LogbookAccess.h`, `LocalLogbookAccess.{h,cpp}`, `RemoteLogbookAccess.{h,cpp}` | What a window talks to |
| `src/models/logbook/ContactInProgress.{h,cpp}` | The one contact being typed |
| `src/gui/logbook/LogbookWindow.{h,cpp}`, `PanelArea.{h,cpp}`, `LogbookPanel.h`, `LogbookLayouts.{h,cpp}` | The window and its movable panels |
| `src/gui/logbook/panels/*.{h,cpp}` | One pair per panel, named in Tasks 11 to 29 |
| `src/gui/setup/logbook/*.{h,cpp}` | The Logbook section of Setup |
| `resources/maps.qrc`, `resources/maps/{land,states}.json`, `resources/contest/sections.json` | Map outlines and sections |
| `tests/fakes/{FakeLogbookAccess.h,FakeHttpService.{h,cpp},FakeWavelogServer.{h,cpp}}` | Stand-ins |
| `tests/data/logbook/*` | Invented logs and cases shared by the C++ and Swift tests |
| `ios/NereusKit/Sources/NereusModels/Logbook*.swift`, `CallsignCountry.swift` | Contacts, changes, country |
| `ios/NereusKit/Sources/NereusMirror/{LogbookCopy,LogbookClient}.swift` | The phone's copy, outbox and requests |
| `ios/NereusApp/Logbook/*.swift` | Every iPhone and iPad logbook screen |
| `docs/manual/22-logbook.md` | The operator's guide |

### Modify

| Path | Change |
| --- | --- |
| `src/core/LogbookStore.{h,cpp}` | `apply`, undo, queries; the version 1 functions stay for old devices |
| `src/core/LogbookSync.{h,cpp}` | Serves version 1 from the worker; the device side only against an older Core |
| `src/core/wavelog/{WavelogSync,WavelogUploads,WavelogCredentials}` | Version 1 path kept; storage moves to `SignInStore` |
| `src/core/session/{StationCapabilities,StationClient,StationServer,SessionCommandDispatcher}`, `IStationLink.h`, `MirrorPolicy.cpp`, `MirrorSchema.cpp` | `logbookVersion`, the verb, the mirrored object |
| `src/core/station/StationHost.cpp`, `src/models/RadioModel.{h,cpp}` | Own and hand out the logbook |
| `src/core/{WsjtxClient,SpotSourceHost,DxccColorProvider}` | Logged contacts, spot sending, log-based colors |
| `src/gui/MainWindow.{h,cpp}`, `src/gui/SetupDialog.cpp`, `src/gui/containers/ContainerContentRegistry.cpp`, `src/gui/applets/{QsoLogApplet,QrzApplet}` | Panels in the main window, the Logbook section |
| `ios/NereusApp/{App,Tools,Setup,Main,Band,iPad}` | The Logbook row, settings, LOG button, iPad panel |
| `CMakeLists.txt`, `tests/CMakeLists.txt`, `packaging/`, `docs/` | Sources, tests, notices, documents |

Replaced in Task 11: `src/gui/LogbookDialog.*`. Replaced in Task 18: `src/gui/setup/WavelogPage.*`.

---

## Task 1: Carry the existing Wavelog and logbook work onto current main

**Requirements:** Spec 3, 14 step 1.

**Files:**
- Modify: the 47 files of commit `8c9e0bb76` and the 19 modified files of the combined worktree
- Test: `tests/release/test_wavelog_runtime.py` (untracked there), and the existing logbook tests

**Interfaces:**
- Consumes: nothing.
- Produces: everything listed under "What already exists" as on the branch.

**Acceptance:**
- `git cherry-pick -S 8c9e0bb76` onto `origin/main` applies cleanly (a trial merge did on 2026-12-22), with its
  message reworded to say what it adds. The uncommitted work is taken with `git -C <combined worktree> diff --binary`
  into a patch plus a copy of the untracked test, and applied as a second commit. The diff between the result and the
  combined worktree, limited to these files, shows only changes `main` made since `49005f8ae`.
- `git -C <combined worktree> status --porcelain` is identical before and after.
- A schema 1 log made by the committed code opens and lists the same contacts.
- The Mac, Windows and Debian packages carry Qt's SQLite driver and no other database driver; where only CI can show
  it, a check in the packaging script fails when the driver is missing.

**Verification:** Integration, existing tests. `run-test.sh tst_logbook_store tst_logbook_sync tst_logbook_dialog
tst_qso_log_applet tst_wavelog_sync tst_qrz_lookup tst_dxcc_color_provider tst_spot_table_model
tst_core_has_no_gui_includes` and `python3 -m unittest tests.release.test_wavelog_runtime`. Pre-commit hooks pass,
including the Longpath provenance check.

**Execution note (advisory):** opus. Touches sign-ins, but adds no behavior. No prerequisite; everything follows it.

- [ ] **Step 1:** Cherry-pick, apply the copied patch as its own commit, run the tests, check the original worktree.

## Task 2: Schema 2, permanent identities and the upgrade

**Requirements:** Spec 4.1, 4.3; acceptance rows 1 and 3.

**Files:**
- Create: `src/core/logbook/LogTypes.h`, `src/core/logbook/LogbookSchema.{h,cpp}`,
  `src/core/logbook/ContactFields.{h,cpp}`, `tests/data/logbook/{invented.adi,make_invented_log.py,identity-cases.json,
  country-cases.json}`
- Modify: `src/core/LogbookStore.{h,cpp}` (open and upgrade; version 1 functions keep working on schema 2)
- Test: `tests/tst_logbook_schema.cpp`, `tests/tst_contact_fields.cpp`, `tests/tst_logbook_store.cpp`

**Interfaces:**
- Consumes: `LogEntry`, `AdifLog`, `CtyDatParser`.
- Produces, in namespace `NereusSDR`:
  ```cpp
  enum class LogAction { Add, Edit, Delete, Restore };
  enum class LogSource { Operator, OldDevice, Wavelog, QrzLogbook, Eqsl, Lotw, Wsjtx, Import, Backup };
  struct LogContact { qint64 id{0}; QUuid uid; qint64 rev{0}; QDateTime deletedAt; LogEntry entry;
                      QString field(const QString& adifName) const; };          // ADIF name, upper case
  namespace LogbookSchema {
  constexpr int kVersion = 2;
  QUuid identityFor(const QByteArray& storedAdif);                              // UUID version 5
  struct UpgradeResult { bool ok; bool readOnly; QString reason; QString copyPath; };
  UpgradeResult upgrade(QSqlDatabase& db, const QString& path, const std::function<bool(int step)>& faultForTest = {});
  }
  namespace ContactFields {
  QString modeGroup(const QString& mode, const QString& submode);               // "PHONE", "CW", "DATA"
  struct Derived { QString country, entityPrefix, continent, state, grid; int cqZone{0}, ituZone{0}; };
  Derived derive(const LogEntry& entry);
  QString normalized(const QString& adifName, const QString& value);            // spec 6.3
  QStringList problems(const LogEntry& entry);                                  // spec 8.3 validation, plain words
  }
  ```
- The namespace constant for identities is `7a0c3a0e-6f0b-5d1c-9b1e-4e6572657573`. It never changes. Tables and
  columns are those of spec 4.1, plus `applied_ops(op_id PRIMARY KEY, seq)` and `meta(key PRIMARY KEY, value)` holding
  `book` (the existing book identity, kept) and `head_seq`.

**Acceptance:**
- A schema 1 log holding `invented.adi` (200 invented contacts, unknown `APP_` fields, a contact with no frequency,
  non-Latin names, two contacts differing by one character of comment) upgrades: same count, byte-identical ADIF for
  every contact, `user_version` 2, waiting Wavelog and Core rows still waiting, no other contact queued.
- A forced failure after each step (space check, copy, table creation, contact copy, count check, before commit)
  leaves the original file at schema 1 with every contact readable, opened read and add only, with a
  reason such as "The logbook could not be upgraded. Your log is unchanged."
- The dated copy is `station-logbook-before-upgrade-YYYYMMDD-HHMMSS.sqlite`; a name already in use gets a suffix and
  is never overwritten. Less free space than twice the file plus 50 MB refuses before touching anything.
- A copy and a Core upgraded separately give the same `uid` for all 200 contacts; `identity-cases.json` lists ten ADIF
  texts with their UUIDs, for the Swift side as well.
- Country: from `cty.dat`; an entity marked for WAE only (leading `*`) is reported with its DXCC parent for awards;
  an operator's `COUNTRY` correction wins; a QRZ or ADIF country is used only when `cty.dat` cannot place the call.
  `country-cases.json` holds 40 callsigns with portable prefixes and exact-call exceptions.
- Opening a version 3 file refuses with "This logbook was made by a newer version."

**Verification:** Data loss risk: failure cases written first. `run-test.sh tst_logbook_schema tst_contact_fields
tst_logbook_store tst_logbook_sync`.

**Execution note (advisory):** opus. **Flagged for an early look: it rewrites the operator's log.** Prerequisite Task 1.

- [ ] **Step 1:** The invented log, the identity and country cases, and the failing upgrade tests.
- [ ] **Step 2:** Schema, identity, derived columns and upgrade. Commit.

## Task 3: Change sets, history and undo

**Requirements:** Spec 4.2; acceptance row 2.

**Files:**
- Modify: `src/core/logbook/LogTypes.h`, `src/core/LogbookStore.{h,cpp}`
- Test: `tests/tst_logbook_changes.cpp`

**Interfaces:**
- Consumes: Task 2.
- Produces:
  ```cpp
  struct ContactChange { QUuid uid; LogAction action{LogAction::Edit}; qint64 baseRev{0};
                         QMap<QString, QString> fields; };   // only what changed; an empty value removes the field
  struct ChangeSet { QUuid opId; QUuid groupId; QUuid undoes; QString device; QString title;
                     LogSource source{LogSource::Operator}; QVector<ContactChange> changes; };
  struct ApplyResult { enum class Status { Applied, AlreadyApplied, Refused, Failed };
                       Status status{Status::Failed}; qint64 headSeq{0}; QString reason; QVector<QUuid> blocking; };
  struct LogChange { qint64 seq; QUuid uid; qint64 rev; LogAction action; QMap<QString, QPair<QString, QString>> fields;
                     QDateTime at; QString device; LogSource source; QUuid groupId, opId, undoes; QString title; };
  struct LogGroup { QUuid groupId; QString title, device; LogSource source; QDateTime at; int contacts;
                    bool undone; QString cannotUndo; };
  ApplyResult LogbookStore::apply(const ChangeSet& set);
  ApplyResult LogbookStore::undo(const QUuid& groupId, const QUuid& opId, const QString& device);
  QVector<LogChange> LogbookStore::changesSince(qint64 seq, int limit);
  QVector<LogChange> LogbookStore::historyOf(const QUuid& uid);
  QVector<LogGroup> LogbookStore::groups(int offset, int limit);
  std::optional<LogContact> LogbookStore::contact(const QUuid& uid);
  qint64 LogbookStore::headSeq();
  ```
- A group may span several change sets (a large import), which share `groupId` and have their own `opId`. All other
  writers of contacts, including `saveContact` and version 1's `exchange`, go through `apply`.

**Acceptance:**
- One transaction: a fault injected after the contact write leaves no contact, no history and no queue row.
- The same `opId` twice returns `AlreadyApplied` with the original `headSeq` and writes nothing, including after a
  reopen and when the first application changed nothing.
- An edit to NAME leaves every other byte of the stored ADIF as it was, unknown fields and order included.
- Delete sets `deleted_at`; the contact leaves `page` and counts and appears with the Deleted filter; restore returns
  it. Undoing an add moves the contact to Deleted. Undoing an undo restores the change.
- Undo of a group in which K1ABCD was changed later is `Refused`, `blocking` holds that `uid`, and the reason is
  "K1ABCD was changed after this. Undo that change first." Nothing in the group changes.
- An edit based on a revision older than a delete restores the contact with the edit; a delete based on a revision
  older than another device's edit does not delete. Each writes a history title saying why (spec 5.2 row 3).
- A full disk (SQLITE_FULL through `PRAGMA max_page_count`) returns `Failed` with "There is no room to save. The
  contact is not logged." and the log still opens.

**Verification:** Data integrity: unit, failure cases first. `run-test.sh tst_logbook_changes tst_logbook_store
tst_logbook_sync`.

**Execution note (advisory):** opus. Prerequisite Task 2.

- [ ] **Step 1:** `apply`, history and the version 1 writers through it. **Step 2:** undo and its refusals. Commit.

## Task 4: Filters, pages, totals and questions in the store

**Requirements:** Spec 4.1 (tables), 5.4 (storage), 8.2 (dupe), 8.3 (Log), 12.

**Files:**
- Modify: `src/core/logbook/LogTypes.h`, `src/core/LogbookStore.{h,cpp}`
- Test: `tests/tst_logbook_queries.cpp`

**Interfaces:**
- Consumes: Tasks 2 and 3.
- Produces:
  ```cpp
  struct LogFilter { QString text; QStringList bands, modeGroups, countries, continents, states, grids, locations;
                     QDateTime from, to; QString contestId, park, summit; int confirmed{-1}; bool deleted{false};
                     bool needsYou{false}; QString check; QJsonObject toJson() const;
                     static LogFilter fromJson(const QJsonObject&); };
  struct LogSort { QString column{QStringLiteral("utc")}; bool descending{true}; };
  struct LogPage { QVector<LogContact> rows; qint64 total{0}; };
  struct LogTotals { qint64 contacts{0}; int countries{0}, countriesConfirmed{0}, states{0}, statesConfirmed{0},
                     zones{0}, zonesConfirmed{0}; };
  struct WorkedStatus { bool newCountry{false}, newBand{false}, newMode{false}, dupe{false}, needQsl{false};
                        QString country; QDateTime dupeAt; };
  enum class QuestionKind { SameContact, BothChanged, GoneFromWavelog };
  struct LogQuestion { QUuid id; QuestionKind kind; QVector<QUuid> contacts; QJsonObject details; QDateTime askedAt;
                       QString answer; };
  LogPage LogbookStore::page(const LogFilter&, const LogSort&, qint64 offset, int limit);
  LogTotals LogbookStore::totals(const LogFilter& = {});
  WorkedStatus LogbookStore::worked(const QString& call, const QString& band, const QString& modeGroup,
                                    const QDateTime& now, const QString& contestId);
  QVector<LogContact> LogbookStore::earlierWith(const QString& call, int limit);
  QVector<LogQuestion> LogbookStore::openQuestions();
  bool LogbookStore::saveQuestion(const LogQuestion&);
  ```
  plus plain read and write functions for `locations`, `views` and `alerts`, each row a `QJsonObject` with an `id`,
  recorded through `apply`-style history only where spec 4.2 needs it (contacts). These rows carry their own `rev`.

**Acceptance:**
- On the invented log: text "zone 14 dx" style words match callsign, name, place, country, grid and comment, all words
  required; band and mode group lists combine with "or" inside one filter and "and" between filters.
- A dupe is the same callsign, band and mode group within 24 hours (23 h 59 m yes, 24 h 1 m no), or within the current
  contest whatever the age. FT8 and FT4 are one group; SSB and FM are one group.
- `totals` counts confirmation for DXCC, States and Zones only from LOTW_QSL_RCVD or QSL_RCVD of `Y` or `V`. An eQSL or
  QRZ confirmation alone does not count (spec 7).
- Deleted contacts are in no page, total, dupe or worked answer unless `deleted` is set.
- `EXPLAIN QUERY PLAN` for each single-column filter names an index. With 100,000 invented contacts a filtered page of
  100 returns in under 200 ms on this Mac, printed by the test and asserted at 1 second so load cannot fail it.

**Verification:** Unit. `run-test.sh tst_logbook_queries`.

**Execution note (advisory):** opus. Prerequisite Task 3. Task 5 may start in parallel only in its backup half.

- [ ] **Step 1:** Filters, pages and totals. **Step 2:** Worked status, questions, locations, views, alerts. Commit.

## Task 5: The logbook worker, the service and backups

**Requirements:** Spec 4.4, 4.5, 11 (threads); acceptance row 11; spec 10 last row.

**Files:**
- Create: `src/core/logbook/LogbookWorker.{h,cpp}`, `LogbookService.{h,cpp}`, `LogbookBackups.{h,cpp}`
- Modify: `src/core/station/StationHost.{h,cpp}`, `src/models/RadioModel.{h,cpp}`, `src/core/LogCategories.{h,cpp}`
  (`lcLogbook`), `src/gui/MainWindow.cpp` (a window with its own radio builds the service)
- Test: `tests/tst_logbook_worker.cpp`, `tests/tst_logbook_backups.cpp`

**Interfaces:**
- Consumes: Tasks 2 to 4.
- Produces:
  ```cpp
  class LogbookWorker : public QObject {
  public:
      LogbookWorker(const QString& path, QObject* parent = nullptr);   // opens on its own thread
      template <class R> void ask(QObject* context, std::function<R(LogbookStore&)> work, std::function<void(R)> done);
      void inBatches(QObject* context, std::function<bool(LogbookStore&)> nextBatch, std::function<void()> done);
  signals:
      void opened(bool ok, bool readOnly, const QString& reason);
      void changed(qint64 headSeq);
      void questionsChanged(int open);
  };
  struct LogbookPlaces { QString logPath; QString backupFolder; QString stateFolder; };
  class LogbookService : public QObject {
  public:
      LogbookService(const LogbookPlaces& places, std::function<QDateTime()> now, QObject* parent = nullptr);
      LogbookWorker* worker() const; LogbookBackups* backups() const;
      void request(const QJsonObject& request, const QString& device, QObject* context,
                   std::function<void(QJsonObject)> answer);
      QJsonObject document() const;
  signals:
      void documentChanged();
  };
  struct BackupEntry { QString id; QDateTime at; QString why; qint64 bytes; qint64 contacts; };
  struct BackupPreview { int bringsBack; int movesToDeleted; int changes; QVector<QUuid> samples; };
  ```
- One `LogbookService` per process that owns a radio. `StationHost` owns one and gives it to every `RadioModel` it runs
  with `RadioModel::setLogbookService(LogbookService*)`; two radios on one Core share one log.

**Acceptance:**
- No test or production call opens the log on the GUI, connection or audio thread (`Q_ASSERT` on the thread in
  `LogbookStore::apply` and `page`, active in test builds). The thread runs at `QThread::LowPriority`.
- A 10,000 contact import through `inBatches` lets a `page` request asked in the middle answer before it finishes.
- Nightly at 03:00 local and at start when the last is over 24 hours old; before an import, before a restore, and
  before one action touching 20 contacts (19 makes none). Kept: 14 nightly, 8 weekly (the first of each week), 10 made
  before a change. The clock is injected; 60 simulated nights leave exactly 14 and 8.
- Backups use SQLite's backup operation and pass `PRAGMA integrity_check`; under 500 MB free none is made, none is
  removed, and `document().backup.problem` is "There is not enough free space for new backups."
- Preview of a backup against a log with 3 added, 2 edited and 1 deleted since says brings back 1, moves 3 to Deleted,
  changes 2. Restoring is one group; undoing it gives the log before the restore, contact for contact.
- A backup copied to another folder with another book identity restores there with the same contacts.
- A damaged log file opens as not usable, names the newest good backup, and writes nothing to the damaged file.

**Verification:** Integration with real files and an injected clock. `run-test.sh tst_logbook_worker
tst_logbook_backups tst_core_has_no_gui_includes`.

**Execution note (advisory):** opus. Prerequisite Task 4.

- [ ] **Step 1:** Worker and service, owned by the host. **Step 2:** Backups, preview, restore. Commit.

## Task 6: Version 2 of the exchange, on the Core

**Requirements:** Spec 5.1, 5.3 (old device, new Core), 11; acceptance rows 5 and 6.

**Files:**
- Create: `src/core/logbook/LogbookWire.{h,cpp}`, `src/core/session/LogbookFacade.{h,cpp}`,
  `tests/data/link/v1/sessions/verbs-logbook.json`, `tests/data/logbook/wire-cases.json`
- Modify: `src/core/session/StationCapabilities.{h,cpp}`, `SessionCommandDispatcher.cpp`, `StationServer.{h,cpp}`,
  `StationClient.{h,cpp}`, `IStationLink.h`, `MirrorPolicy.cpp`, `MirrorSchema.cpp`, `src/core/LogbookSync.{h,cpp}`
  (`serve` through the worker), the link documents and manifests named in Global Constraints
- Test: `tests/tst_logbook_link.cpp`, `tests/tst_logbook_wire.cpp`, `tests/tst_logbook_sync.cpp`

**Interfaces:**
- Consumes: `LogbookService::request`, `changesSince`, `apply`.
- Produces: capability `int logbookVersion = 0;`, set to 2 for a peer that declares feature `"logbook"` 2; verb
  `logbook.exchange.v2` with one Utf8 argument `batch` and result field `batch`, `"requires": {"logbookVersion": 2}`;
  and the mirrored object `logbook` (`LogbookFacade`, properties `json` and `revision`). Messages:
  ```json
  {"v":2,"type":"exchange","book":"<uuid>","after":123,"changes":[{"op":"","group":"","undoes":"","title":"","at":"",
     "contacts":[{"uid":"","action":"add|edit|delete|restore","base":4,"fields":{"NAME":"Ann"}}]}]}
  {"v":2,"type":"exchange","book":"<uuid>","head":456,"more":false,"results":[{"op":"","status":"applied|already|refused|failed","reason":""}],
     "changes":[{"seq":124,"uid":"","rev":5,"action":"edit","fields":{"NAME":["","Ann"]},"at":"","device":"","source":"","group":"","op":"","undoes":"","title":""}]}
  {"v":2,"type":"snapshot","after":0}
  {"v":2,"type":"snapshot","book":"<uuid>","head":456,"rows":[{"n":1,"uid":"","rev":5,"deleted":"","adif":""}],"next":64}
  {"v":2,"type":"lookup|answer|service|backup|spot", ...}
  {"v":2,"error":"plain words"}
  ```
  Mirrored document: `{"version":2,"book","head","contacts","questions","services":[{"id","state":"ok|off|waiting|
  broken","problem","waiting","lastOk"}],"backup":{"last","problem"}}`.

**Acceptance:**
- The gate is version 1's gate unchanged (paired and authenticated, complete session, not closing, role Local, one
  Utf8 argument) plus the declared feature. For each condition missing in turn: refused, the store untouched, and
  nothing about the log in the reply. A peer without the feature never sees the mirrored object or the capability.
- An answer arrives after the worker finishes. The handler returns at once; a session that closed or was replaced
  meanwhile gets nothing; the same command id sent again while the first is running does not run twice.
- Limits: 64 contacts, 192 KiB a batch, 256 KiB a request, a request over them refused without parsing it further. A
  reply always holds at least one change, and `more` is true when others remain.
- A wrong `book`, or `after` beyond `head`, answers `{"error":"","resync":true}`. A snapshot taken while contacts are
  changing, followed by an exchange from its first page's `head`, gives the Core's exact log.
- Nothing polls under version 2. The mirrored object's `head` tells a device when to ask. A version 1 exchange that
  carries and returns no contact logs nothing above debug level (today each device logs two lines every 3 seconds).
- While a 10,000 contact log is copied to a new device, no handler on the Core's control thread runs longer than
  50 ms (on 2026-12-21 the first copy held it for up to 6.5 s).
- A version 1 device adds contacts to the upgraded Core and receives new ones; an edit made on the Core does not reach
  it and does not break it; a contact it sends again after a lost reply is not doubled.
- No reply, mirrored object or log line contains the invented sign-in words used by the test.

**Verification:** Networking and authorization: integration over the loopback station. `run-test.sh tst_logbook_link
tst_logbook_wire tst_logbook_sync tst_link_surface_manifest tst_link_surface_manifest_regen`, then
`python3 scripts/render-link-tables.py --check`.

**Execution note (advisory):** opus. **Flagged for an early look: it decides who may read and change the log.**
Prerequisite Task 5.

- [ ] **Step 1:** Refusal cases first, then the capability, verb and late answers. **Step 2:** Messages, mirrored
  object, version 1 through the worker, link documents. Commit.

## Task 7: The device side: copy, outbox, offline merging and questions

**Requirements:** Spec 5.1 to 5.4; acceptance rows 4 and 5.

**Files:**
- Create: `src/models/logbook/LogbookAccess.h`, `LocalLogbookAccess.{h,cpp}`, `RemoteLogbookAccess.{h,cpp}`,
  `tests/fakes/FakeLogbookAccess.h`, `tests/data/logbook/merge-cases.json`
- Modify: `src/core/LogbookStore.{h,cpp}` (outbox, replaying changes into a copy), `src/core/logbook/LogbookService.cpp`
  (raising and answering SameContact), `src/models/RadioModel.{h,cpp}` (`logbook()`), `src/gui/MainWindow.cpp`
- Test: `tests/tst_logbook_access.cpp`, `tests/tst_logbook_merge.cpp`

**Interfaces:**
- Consumes: Task 6.
- Produces:
  ```cpp
  class LogbookAccess : public QObject {                      // NEREUS_CORE_EXPORT
      Q_OBJECT
  public:
      enum class State { Ready, NeedsNewerCore, NotConnected };
      virtual State state() const = 0;
      virtual QString unavailableReason() const = 0;          // empty when Core requests can be made
      virtual LogbookWorker* log() const = 0;                 // this computer's copy, or the log itself
      virtual int waiting() const = 0;                        // changes the Core has not confirmed
      virtual QJsonObject document() const = 0;
      virtual void apply(ChangeSet set, std::function<void(ApplyResult)> done) = 0;
      virtual void undo(const QUuid& groupId, std::function<void(ApplyResult)> done) = 0;
      virtual void ask(const QJsonObject& request, std::function<void(QJsonObject)> done) = 0;   // Core requests
  signals:
      void changed(); void documentChanged(); void stateChanged();
  };
  LogbookAccess* RadioModel::logbook() const;                 // never null
  ```
  Reasons, exactly: "This Core needs an update to receive corrections." and "Connect to the Core to do this."
  An answer request is `{"type":"answer","question":"<uuid>","choice":"keepOne|keepBoth|merge|putBack|deleteHere",
  "fields":{"NAME":"ours|theirs"}}`.

**Acceptance:** Two device stores and one Core over the loopback station, from `merge-cases.json` so Swift runs the same:
- Each row of spec 5.2 gives its result on all three logs, in both arrival orders where order matters.
- Same station on two devices, one offline, same band and mode group: 9 m 59 s apart raises one question; 10 m 1 s
  raises none; both online raises none. "Yes, keep one" keeps the copy that raised it, fills only its blanks, moves the
  other to Deleted, as one group that undoes. "No, keep both" is not asked again after a reopen.
- A reply lost after the Core applied a change, then the same outbox sent again: applied once.
- A change of the Core's `book` or a gap in `seq` takes a fresh snapshot into a new file, swaps it in only when
  complete, and then sends the outbox. A link that drops at every page of the snapshot leaves the old copy in use.
- Against a Core at version 1: adding still copies both ways, an edit stays in the outbox, `waiting()` counts it, the
  reason is shown, and it goes through after that Core is updated.
- An existing schema 1 copy upgrades and does not send its contacts to the Core as new.
- Connected to a version 2 Core with nothing changing, a device sends no exchange in 60 simulated seconds; a contact
  added on another device arrives without polling. Against a version 1 Core, which cannot tell anyone, it asks at
  once after a local add and otherwise every 30 seconds, in place of `LogbookSync`'s 3 seconds.

**Verification:** Integration. `run-test.sh tst_logbook_access tst_logbook_merge tst_logbook_link`.

**Execution note (advisory):** opus. Prerequisite Task 6. Tasks 8 and 10 can start once it lands, in parallel.

- [ ] **Step 1:** The copy, outbox and snapshot swap. **Step 2:** Merging, SameContact and answers. Commit.

## Task 8: Sign-ins, HTTPS rules and the sending queue

**Requirements:** Spec 7 (sending), 10, 11; acceptance rows 6 and 10 (words and counts).

**Files:**
- Create: `src/core/logbook/{SignInStore,ServiceHttp,ServiceQueue}.{h,cpp}`, `tests/fakes/FakeHttpService.{h,cpp}`
- Modify: `src/core/wavelog/{WavelogCredentials,WavelogUploads}.{h,cpp}`, `src/core/logbook/LogbookService.{h,cpp}`,
  `packaging/deb/` (only if the existing two credentials do not cover it)
- Test: `tests/tst_logbook_sign_ins.cpp`, `tests/tst_logbook_service_queue.cpp`, `tests/tst_wavelog_sync.cpp`

**Interfaces:**
- Consumes: Tasks 3 and 5.
- Produces:
  ```cpp
  struct SignIn { QString user; QString secret; QJsonObject options; };   // options holds nothing secret
  class SignInStore { public: virtual ~SignInStore() = default;
      virtual std::optional<SignIn> read(const QString& service) = 0;
      virtual bool write(const QString& service, const SignIn&) = 0;
      virtual bool forget(const QString& service) = 0;
      static std::unique_ptr<SignInStore> forCore(const QString& stateFolder);     // the encrypted service store
      static std::unique_ptr<SignInStore> forDesktop();                             // the system credential store
  };
  enum class ServiceProblem { None, KeyRefused, NoAnswer, KeyLacksPermission, TooOld, PasswordRefused,
      SubscriptionEnded, CertificateExpired, ProgramMissing, NotHeard, BadAnswer, StorageFull };
  struct ServiceReply { int status{0}; QByteArray body; QString contentType; int retryAfterSec{0};
                        enum class Failure { None, NoAnswer, Insecure, Redirect, TooLarge } failure; };
  class ServiceHttp { public: void send(const QNetworkRequest&, const QByteArray& verb, const QByteArray& body,
      QObject* context, std::function<void(ServiceReply)>); };                      // 30 s, 32 MiB
  class LogService { public: virtual QString id() const = 0; virtual void work() = 0; /* one request at a time */
      virtual void request(const QJsonObject&, std::function<void(QJsonObject)>) = 0; };
  ```
  Service ids: `wavelog`, `qrz`, `qrzLogbook`, `eqsl`, `lotw`, `wsjtx`, `cluster`, `pota`, `sota`. Service requests:
  `{"type":"service","service":"<id>","do":"state|set|test|signIn|signOut|retry|..."}`.
  `QString problemText(const QString& service, ServiceProblem, qint64 waiting)` is the only source of the words.

**Acceptance:**
- An existing Wavelog key saved by today's build is found without asking again, in both stores, and stays readable by
  that build (rollback). A failed `test` leaves the previous sign-in in use. No request can read a secret back.
- Every row of spec 10 has its words in one table-driven test, ends with the waiting count, and says "Nothing is lost."
  only where the contacts are held by us (so not for WSJT-X's own log, nor a contact that could not be saved).
- Waits after failures are 30 s, 1 m, 2 m, 5 m, 15 m, then hourly, with an injected clock; `Retry-After` overrides
  them. A refused sign-in pauses that service only, and no other request is made with it until it is replaced.
- One refused contact is listed with its reason and the next one goes. Restarting keeps attempts, times and reasons.
- `http://` to any other host than this computer, a 301 to another host, a body over the limit and a reply that stops
  halfway each fail as named, with no sign-in sent anywhere else and none in the captured log output.

**Verification:** Secrets: refusal cases first, against `FakeHttpService`. `run-test.sh tst_logbook_sign_ins
tst_logbook_service_queue tst_wavelog_sync`, and `python3 -m unittest tests.release.test_wavelog_runtime`.

**Execution note (advisory):** opus. **Flagged for an early look: sign-ins.** Prerequisite Task 5.

- [ ] **Step 1:** One sign-in store that reads today's saved key. **Step 2:** HTTPS rules, queue, words. Commit.

## Task 9: QRZ lookups on the Core

**Requirements:** Spec 7 (QRZ lookups), 8.2, 10, 11; decision 4; acceptance rows 9 and 18.

**Files:**
- Create: `src/core/qrz/QrzLookupService.{h,cpp}`
- Modify: move `src/gui/qrz/QrzClient.{h,cpp}` to `src/core/qrz/` with `git mv` (header, copyright and behavior intact,
  export macro changed to `NEREUS_CORE_EXPORT`), `CMakeLists.txt`, `src/gui/applets/QrzApplet.{h,cpp}`,
  `src/gui/MainWindow.cpp` (`qrzPositionLookup`), `src/core/logbook/LogbookService.cpp`, the provenance rows that name
  the old path
- Test: `tests/tst_qrz_lookup.cpp`, `tests/tst_qrz_lookup_service.cpp`

**Interfaces:**
- Consumes: `SignInStore`, `ServiceHttp` rules, `LogbookAccess::ask`.
- Produces: `{"type":"lookup","call":"K1ABCD","photo":false}` answers `{"found":true,"record":{"call","name","street",
  "city","state","county","country","grid","lat","lon","class","born","email","web","qslVia","lotw","eqsl","mailQsl",
  "photoUrl"},"source":"qrz|cache","problem":""}`; with `"photo":true` it answers `{"photo":"<base64 JPEG>"}`.

**Acceptance:**
- Two devices asking for the same callsign within a session cause one request. An expired session signs in again once.
  "Not found" is cached for the session and is not an error. Wrong password gives PasswordRefused and one attempt only.
- Photos: only `image/jpeg`, `image/png` and `image/gif`, decoded and scaled by the Core to at most 480 px and 96 KiB of
  JPEG. A 40 MB file, a declared 60,000 px image, HTML labeled as an image and an `http://` address each give no photo
  and no error on screen.
- A desktop with a saved QRZ sign-in is offered "Use this sign-in on the Core for every device?" once. Nothing is sent
  without a press; "Not now" is remembered.
- The Core has no sign-in but this desktop does: the desktop looks up by itself, as today. With an older Core too.
- QRZ gives no answer: the reply is `NoAnswer`, and callers still get what the log knows (Task 11).

**Verification:** Integration with `FakeHttpService`, including damaged XML. `run-test.sh tst_qrz_lookup
tst_qrz_lookup_service tst_core_has_no_gui_includes tst_spot_beam_turner`.

**Execution note (advisory):** opus. Prerequisites Tasks 7 and 8.

- [ ] **Step 1:** Move the client, tests unchanged and green. **Step 2:** The Core service, photos, the offer. Commit.

## Task 10: The logbook window and its movable panels

**Requirements:** Spec 8.1; decisions 2 and 12; section 12 (opens under 1 second).

**Files:**
- Create: `src/gui/logbook/LogbookWindow.{h,cpp}`, `PanelArea.{h,cpp}`, `LogbookPanel.h`, `LogbookLayouts.{h,cpp}`
- Modify: `src/gui/MainWindow.{h,cpp}` (Tools > Logbook… opens it), `CMakeLists.txt`,
  `tests/visual/{PreviewScenes,PreviewData}.cpp` (scenes `look-logbook-*` fed by the invented log)
- Test: `tests/tst_logbook_window.cpp`

**Interfaces:**
- Consumes: `LogbookAccess`, `LogTotals`.
- Produces:
  ```cpp
  class LogbookPanel : public QWidget { public:
      virtual QString id() const = 0; virtual QString title() const = 0; virtual QSize usableMinimum() const = 0; };
  using PanelFactory = std::function<LogbookPanel*(QWidget* parent)>;
  class PanelArea : public QWidget { public:
      void addKind(const QString& id, const QString& title, PanelFactory);
      void show(const QString& id); void close(const QString& id); void fill(const QString& id);   // fill toggles
      QJsonObject arrangement() const; bool setArrangement(const QJsonObject&);
  signals: void sendToMainWindow(const QString& id); void arrangementChanged(); };
  void LogbookWindow::showLayout(const QString& name);  // Operate, Map, Digital, DX chase, Contest,
                                                        // Parks and summits, Review, Awards, Stats, Sync
  ```
  Panel ids: `new`, `station`, `log`, `map`, `onAir`, `bandMap`, `awards`, `stats`, `contest`, `parks`,
  `confirmations`, `checkLog`, `sync`, `alerts`, `wsjtx`, `locations`, `backups`, `qrzLogbook`. A layout naming a panel
  whose task has not landed leaves it out. Settings: `Logbook/Layout`, `Logbook/Layouts/<name>` (JSON),
  `Logbook/WindowGeometry`.

**Acceptance:**
- Every panel can be dragged to another place, resized by its divider, made to fill the window and put back, closed and
  reopened from Panels, all also from its menu by keyboard. At 900 x 600 and 1512 x 869 no divider position makes a
  panel narrower than its `usableMinimum()`, and every divider can be moved back from any position it reached.
- **Reset this layout** changes that layout only. A damaged saved arrangement falls back to the layout's own, silently.
- Header: frequency, band, mode, transmit slice, UTC, the trail (this computer, Core, Wavelog, QRZ), the location, DXCC,
  States and Zones confirmed, contact count. With no radio the first four show a dash.
- The window follows the radio's frequency at no more than 10 updates a second.

**Verification:** UI. `run-test.sh tst_logbook_window`; then `python3 tests/visual/capture.py --out <dir> --scenes
'look-logbook-*' --jobs 4` with the load gate held, read beside the mockup's frame and header at both sizes. Mockup:
desktop, all layouts.

**Execution note (advisory):** opus. Prerequisite Task 7; parallel with Tasks 8 and 9 in a worktree.

- [ ] **Step 1:** Panel area with its tests. **Step 2:** Window, header, layouts, scenes, read captures. Commit.

## Task 11: The contact in progress, New contact, and Station

**Requirements:** Spec 8.2, 8.3 (New contact, Station and QRZ), decision 3, goal 1, section 10 last row.

**Files:**
- Create: `src/models/logbook/ContactInProgress.{h,cpp}`,
  `src/gui/logbook/panels/{NewContactPanel,StationPanel}.{h,cpp}`
- Modify: `src/gui/applets/{QsoLogApplet,QrzApplet}.{h,cpp}`, `src/gui/containers/ContainerContentRegistry.cpp`,
  `src/gui/MainWindow.{h,cpp}` (`logRadioSnapshot` feeds it; panels to and from the main window)
- Delete: `src/gui/LogbookDialog.{h,cpp}`, `tests/tst_logbook_dialog.cpp` (its import and export move to Task 12)
- Test: `tests/tst_contact_in_progress.cpp`, `tests/tst_qso_log_applet.cpp`, `tests/tst_logbook_entry_panels.cpp`

**Interfaces:**
- Consumes: `LogbookAccess`, `WorkedStatus`, lookups (Task 9).
- Produces:
  ```cpp
  struct RadioNow { qint64 hz{0}; QString band, mode, submode, slice; double watts{0}; bool known{false}; };
  class ContactInProgress : public QObject { public:
      enum class Origin { Empty, Typed, Log, Qrz, Radio };
      void setCall(const QString&); void type(const QString& adifName, const QString& value);
      QString value(const QString& adifName) const; Origin origin(const QString& adifName) const;
      void setRadio(const RadioNow&); void setLocation(const QString& id); void setContest(const QString& id);
      WorkedStatus worked() const; QString problem() const; void log(); void clear();
  signals: void changed(); void logged(const QUuid& uid); void notLogged(const QString& reason); };
  ContactInProgress* RadioModel::contactInProgress() const;
  ```
  Main window ids stay `applet:qso_log` and `applet:qrz`.

**Acceptance:**
- Typing K1ABCD in the QSO Log panel, the QRZ panel or the window shows the same station in all three. Details come
  from the last contact first, marked LOG, then QRZ, marked QRZ. A value the operator typed is never replaced, also
  when an answer for an earlier callsign arrives late.
- Reports start at 59 for phone, 599 for CW, -10 for FT8 and FT4, and follow a mode change only while untouched.
- Lamps match `WorkedStatus`, plus Alert (Task 19), LoTW and QRZ. A dupe is shown and does not stop logging.
- The saved frequency, band and mode are those of the transmit slice when Enter was pressed, also when it is retuned a
  moment later. With no radio the operator picks them; Log contact is disabled with "Choose a band and mode."
- Enter logs, clears and returns to the callsign. Esc clears. If the log cannot be saved the form keeps everything and
  says why. A key press handled with 100,000 contacts takes under 50 ms (measured in Task 35).
- "Your first 20m contact with them" style line, bands and modes worked and confirmed, earlier contacts, and one press
  that fills blank details of a chosen earlier contact as one undoable change. Turn beam uses `RotorRoute` and is
  disabled with a reason when there is no rotor or no heading.
- Any panel sent to the main window works there and returns to the layout it left.
- A missing name shows blank; the test searches every label in both panels for "null", "undefined" and "nan".

**Verification:** Unit and UI. `run-test.sh tst_contact_in_progress tst_qso_log_applet tst_logbook_entry_panels
tst_container_picker_catalog`; captures `look-logbook-operate`, `look-logbook-main-window` read beside the mockup.

**Execution note (advisory):** opus. Prerequisites Tasks 9 and 10.

- [ ] **Step 1:** `ContactInProgress` and its tests. **Step 2:** The two panels in both windows. Commit.

## Task 12: The Log panel, editing and files

**Requirements:** Spec 8.3 (Log), 8.4 (ADIF, CSV), 4.2; acceptance rows 2 and 13.

**Files:**
- Create: `src/gui/logbook/panels/{LogTablePanel,ContactEditor,ImportPreview}.{h,cpp}`,
  `src/gui/logbook/LogTableModel.{h,cpp}`, `src/core/logbook/LogFiles.{h,cpp}`
- Test: `tests/tst_log_table_panel.cpp`, `tests/tst_log_files.cpp`

**Interfaces:**
- Consumes: `LogFilter`, `LogSort`, `LogPage`, `apply`, `undo`, `ContactFields::problems`, `AdifLog`.
- Produces: `LogFiles::writeAdif(QIODevice&, contacts)`, `writeCsv(QIODevice&, contacts, columns)`,
  `ImportPlan LogFiles::plan(LogbookStore&, const QByteArray& adif)` with counts `fresh`, `duplicate`, `similar`,
  `unreadable`; `LogTablePanel::showFilter(const LogFilter&)`, used by every panel that opens contacts;
  `ContactEditor::open(QVector<QUuid>)`.

**Acceptance:**
- The table reads pages of 100 and never the whole log. Sorting, chosen columns, filters, the date bar, saved views,
  multi-select, Deleted and Restore work, and column choice is kept per computer.
- Editing 5 contacts with different names and changing only Comment saves only COMMENT; Name shows "(different)". It is
  one group with one undo. 20 contacts makes a backup first.
- A frequency of 14.250 with band 40m, a grid "ZZ99", a time tomorrow and an empty callsign are each refused beside the
  field in plain words. A 60m or 6m frequency at a band edge is accepted.
- Import shows its plan before anything is added. Cancel adds nothing. Importing the same file twice adds nothing.
  Import marks nothing as sent and queues nothing until the operator chooses "Send these to my services".
- Export then import into an empty log gives the same contacts, unknown fields included. CSV quotes commas, quotes and
  line breaks, and a value beginning with `=`, `+`, `-` or `@` cannot run as a formula in a spreadsheet, except a plain
  number such as a report of -10.

**Verification:** UI and data. `run-test.sh tst_log_table_panel tst_log_files`; captures `look-logbook-review` and the
editor.

**Execution note (advisory):** opus. Prerequisite Task 10; parallel with Tasks 11 and 13.

- [ ] **Step 1:** Table, filters, views. **Step 2:** Editor. **Step 3:** Import and export. Commit.

## Task 13: The map

**Requirements:** Spec 8.3 (Map, small beam map), 9.1 (works offline).

**Files:**
- Create: `src/gui/logbook/panels/MapPanel.{h,cpp}`, `src/core/logbook/MapGeometry.{h,cpp}`, `resources/maps.qrc`,
  `resources/maps/{land,states}.json`, `scripts/make-map-outlines.py`
- Modify: `packaging/third-party-licenses/` (Natural Earth, public domain), `CMakeLists.txt`,
  `src/gui/logbook/panels/StationPanel.cpp` (small map)
- Test: `tests/tst_map_geometry.cpp`, `tests/tst_map_panel.cpp`

**Interfaces:**
- Consumes: `GreatCircle`, `LogPage`, spots from `RadioModel`'s spot model.
- Produces: `MapGeometry::beam(center, point)` (azimuthal equidistant), `flat(point)`, `path(a, b, steps)`,
  `gridSquare(grid)`, `dayNight(utc)`; `MapPanel::showContacts(const LogFilter&)`. The two JSON files are arrays of
  rings of `[lon, lat]` to 2 decimals, together under 400 KB, and are the ones the iPhone uses.

**Acceptance:**
- From FN31 to JN58 the beam map's angle equals `GreatCircle`'s bearing within 0.5 degrees. A path across the date
  line draws as two pieces on the flat map, with none crossing the whole map.
- The subsolar point at the March equinox 12:00 UTC is within 2 degrees of 0, 0 (equation of time included).
- World and beam views, paths, grid squares, day and night, live spots, color by band or confirmation, and replay each
  switch on and off. 100,000 contacts draw as grouped squares and points without loading all rows.
- The panel resizes from its `usableMinimum()` to a full window and keeps its place. Selecting a dot selects the
  contact; two contacts on one spot offer a list.
- Contacts with no grid use their country's position and are drawn hollow, with a line saying how many.

**Verification:** UI. `run-test.sh tst_map_geometry tst_map_panel`, `python3 scripts/check-third-party-licenses.py`;
captures `look-logbook-map` and `look-logbook-map-beam`.

**Execution note (advisory):** opus. Prerequisite Task 10. The data files come from the lane's `refs/data/`.

- [ ] **Step 1:** Outlines and geometry. **Step 2:** Panel and small map. Commit.

## Task 14: Wavelog version 2: sending

**Requirements:** Spec 6.1, 6.2, 6.4, 6.8; acceptance rows 7 and 9.

**Files:**
- Create: `src/core/wavelog/WavelogV2Client.{h,cpp}`, `src/core/wavelog/WavelogMirror.{h,cpp}`,
  `tests/fakes/FakeWavelogServer.{h,cpp}`
- Modify: `src/core/wavelog/{WavelogSync,WavelogUploads}.{h,cpp}`, `src/core/logbook/LogbookService.cpp`
- Test: `tests/tst_wavelog_v2.cpp`, `tests/tst_wavelog_sync.cpp`

**Interfaces:**
- Consumes: `ServiceHttp`, `ServiceQueue`, `SignInStore`.
- Produces: `WavelogV2Client` with `token`, `list(sinceId, page)`, `one(id)`, `add(contact, station)`,
  `change(id, fields)`, `remove(id)`, `stations`, `sendRadio(hz, mode)`; `WavelogMirror : LogService` with id
  `wavelog`. Field names, limits, paging and error codes are read from `refs/wavelog/application/libraries/api_v2/`
  (`Qso_resource.php`, `Station_resource.php`, `Radio_resource.php`, `Token_resource.php`, `Api_v2_resource.php`) and
  cited in the code. Permissions: `qso:read`, `qso:write`, `qso:delete`, `station:read`, `radio:write`.
  `FakeWavelogServer` answers from the same files' rules, including the duplicate refusal in the same minute.

**Acceptance:**
- A new contact, a correction (only its changed fields, frequency in hertz) and a deletion are sent at once and recorded
  in `wavelog_links` with the values Wavelog reported back.
- The reply to an add is lost after Wavelog stored it: the retry finds that contact and links it. One contact there.
- A duplicate refusal links the existing contact when it is free. When it is linked to another of ours, ours is listed
  with "Wavelog already has this station in the same minute and will not take another." and the next contact goes.
- Before a change or removal the contact is read again. If Wavelog changed it meanwhile nothing is sent and the compare
  in Task 15 decides.
- Each permission missing in turn: `KeyLacksPermission` names it in Wavelog's words, and what the key still allows
  continues. Wavelog 3.0 gives TooOld and new contacts still go. Fields Wavelog cannot change are not sent and are not
  counted as differences.
- The key in use today keeps adding contacts and sending the radio through version 1, with "This key can only add
  contacts". Replacing it keeps every waiting contact, and sends none until the first look is answered.
- Frequency and mode go at most twice a second, the last value always arrives, and only from the transmit slice.

**Verification:** Networking: integration with the stand-in. `run-test.sh tst_wavelog_v2 tst_wavelog_sync
tst_logbook_service_queue`.

**Execution note (advisory):** opus. Prerequisite Task 8. Wavelog is MIT: read for facts; port nothing without a header.

- [ ] **Step 1:** Client and stand-in. **Step 2:** Sending, linking, the old key. Commit.

## Task 15: Wavelog version 2: receiving, comparing and the first look

**Requirements:** Spec 6.2, 6.3, 6.5, 6.6, 6.7, 5.4; decision 6; acceptance row 7.

**Files:**
- Create: `src/core/wavelog/WavelogCompare.{h,cpp}`, `tests/data/logbook/wavelog-compare-cases.json`
- Modify: `src/core/wavelog/WavelogMirror.{h,cpp}`, `src/core/logbook/LogbookService.cpp`
- Test: `tests/tst_wavelog_compare.cpp`, `tests/tst_wavelog_mirror.cpp`

**Interfaces:**
- Consumes: Task 14, `apply`, questions.
- Produces: pure functions `FieldDecision decide(core, wavelogNow, wavelogLast)` with `Take`, `Send`, `Nothing`, `Ask`;
  `FirstLook compareLogs(ours, theirs)` with `same`, `onlyWavelog`, `onlyHere`, `different`, `unsure`. Service requests
  `checkNow`, `firstLook`, `match` (`{"bringIn":true,"send":true}`), `locations`, `mapLocations`
  (`{"<our id>": 3, "<our id>": "doNotSend"}`).

**Acceptance:**
- Every row of the spec 6.3 table and each normalization, from the cases file. A value taken from Wavelog causes no
  request back to Wavelog.
- New contacts arrive within one 5 minute look, and corrections and removals within one hourly reading or **Check now**,
  on the injected clock.
- A reading is discarded, with no change and no question, when a page is missing, a page fails, the total changes
  between pages, a contact appears twice, the count differs from the total, or Wavelog answers with an empty log and
  status 200 after having had contacts and a differing total.
- One contact gone from a complete reading: a question, and the contact stays until answered. 19 gone: 19 questions. 20
  gone: one question that says to check Wavelog first. "Keep, and put back in Wavelog" adds it and links the new
  number; "Delete here too" is one undoable group.
- We deleted a contact and Wavelog corrected it since: it returns with the correction and a history line saying why.
- First look on 200 against 180 contacts with every category: nothing is written on either side before **Match the
  logs**, then a backup is made first. A match needs callsign, band, mode group and 2 minutes, exactly one on each side.
  Two candidates are shown as unsure and neither is touched. Each checkbox off leaves that side alone.
- A new server address, or a key whose token belongs to another account, is a new destination: the old links are kept
  and unused, and the first look runs again.
- A callsign correction that changes the country is sent, and its history line says Wavelog still shows the old
  country. Contest name, operator and the country correction stay here and raise no difference.
- An unmapped location sends nothing and says so. An unknown Wavelog location is added here. The stand-in fails the test
  if any request writes to a station location.

**Verification:** Data loss risk: failure cases first. `run-test.sh tst_wavelog_compare tst_wavelog_mirror
tst_wavelog_v2`.

**Execution note (advisory):** opus. **Flagged for an early look: it can change and delete contacts because of what
Wavelog says.** Prerequisite Task 14.

- [ ] **Step 1:** The pure comparison. **Step 2:** Timed readings and questions. **Step 3:** First look, locations. Commit.

## Task 16: The same exchange against a real Wavelog 3.2.6

**Requirements:** Acceptance row 8.

**Files:**
- Create: `tests/live/wavelog/{compose.yml,run.sh,README.md}`, `tests/live/wavelog/wavelog_live_check.cpp` (a program,
  excluded from `all` and not registered with ctest)
- Modify: `tests/CMakeLists.txt`, and `FakeWavelogServer` wherever the real one behaves differently

**Interfaces:**
- Consumes: Tasks 14 and 15.
- Produces: findings in `tests/live/wavelog/README.md`, each with the request and what came back.

**Acceptance:**
- `ghcr.io/wavelog/wavelog:3.2.6` and its database run on 127.0.0.1 only, on a private Docker network, with a throwaway
  user and only invented contacts. `run.sh` refuses an address that is not 127.0.0.1 and removes the volumes at the end.
- Add, correct, delete, look for new, full compare, lost reply, duplicate refusal, first look, each missing permission,
  and the version 1 key all behave as the stand-in does. Every difference is fixed in the client and the stand-in, with
  a case added to the Task 14 or 15 tests.
- A 12,000 contact log reads completely across pages.

**Verification:** Integration against the real program. `tests/live/wavelog/run.sh`, then the Task 14 and 15 tests that
changed.

**Execution note (advisory):** opus. Docker must be running; pulling the images uses the network, which the controller
does before dispatch. Prerequisite Task 15.

- [ ] **Step 1:** Bring it up, run the check, fix differences, record findings, take it down. Commit.

## Task 17: Sync and history, questions, locations and backups on screen

**Requirements:** Spec 8.1 (strip), 8.3 (Sync and history, Station locations, Backups), 5.4, 10; acceptance row 10.

**Files:**
- Create: `src/gui/logbook/panels/{SyncPanel,QuestionView,LocationsPanel,BackupsPanel}.{h,cpp}`,
  `src/gui/logbook/ProblemStrip.{h,cpp}`
- Test: `tests/tst_logbook_sync_panel.cpp`, `tests/tst_logbook_problem_strip.cpp`

**Interfaces:**
- Consumes: `LogbookAccess::document()`, `groups`, `undo`, `openQuestions`, backup requests, `problemText`.
- Produces: `ProblemStrip::fixRequested(const QString& service)` (Setup opens at that page in Task 18).

**Acceptance:**
- Each problem of spec 10 renders its words, its fix and the true waiting count. **Later** quiets the strip until local
  midnight; the trail's dot stays amber or red. Two problems show one strip with the more serious first and "1 more".
- A BothChanged question lists only the differing lines, each with Ours and Wavelog's; the answer sends the choices.
  When Wavelog cannot be reached, or the key lacks permission, the buttons are disabled with that reason.
- All three kinds of question show both contacts or both values and their buttons in the spec's words. SameContact and
  GoneFromWavelog, single and grouped, each have a capture.
- A question answered on another device leaves this screen within one mirrored update, without a message.
- History shows what, who, when and from where. Undo on a blocked group is disabled with `cannotUndo` beside it.
- **Look…** shows the three counts and samples before Restore can be pressed. Second copy on this computer saves the
  newest backup into a chosen folder.

**Verification:** UI. `run-test.sh tst_logbook_sync_panel tst_logbook_problem_strip`; captures `look-logbook-sync`,
`look-logbook-question-*` and one per problem.

**Execution note (advisory):** opus. Prerequisites Tasks 10 and 15.

- [ ] **Step 1:** Strip and Sync. **Step 2:** Questions, locations, backups. Commit.

## Task 18: The Logbook section in Setup

**Requirements:** Spec 8.5, 6.1 (permissions), 6.5, 6.8, 11.

**Files:**
- Create: `src/gui/setup/logbook/{LogbookOverviewPage,WavelogLogPage,QrzPage,LotwPage,EqslPage,WsjtxPage,
  SpotsPage,ServicePage}.{h,cpp}`
- Modify: `src/gui/SetupDialog.cpp` (category **Logbook**; `SetupScope::Core` for the Core's services, `ThisComputer`
  for LoTW and WSJT-X), `src/gui/MainWindow.cpp`, `src/core/session/StationCatalog.cpp`,
  `src/gui/applets/QrzApplet.cpp` (its sign-in points here)
- Delete: `src/gui/setup/WavelogPage.{h,cpp}`
- Test: `tests/tst_setup_logbook_pages.cpp`

**Interfaces:**
- Consumes: service requests, `firstLook`, `match`, `mapLocations`.
- Produces: `ServicePage` base (status line, fields, **Test and save**, **Disconnect**, where it runs). The eQSL, LoTW
  and WSJT-X pages are complete here and speak the requests that Tasks 21, 26 and 27 answer; until those land the Core
  answers "This service is not ready in this version." and the page shows it.

**Acceptance:**
- A saved key or password is never shown; the field reads "Saved" with **Replace…**. A failed test names the problem,
  and the previous sign-in keeps working. No request made by **Test everything** adds, changes or deletes anything.
- Wavelog lists the five permissions in Wavelog's words, with a mark by each one the key has, then the location map, then
  **First look at both logs** with its counts, two checkboxes and **Match the logs**.
- Labels read "Runs on the Core", "Runs on this Mac" (or PC, or computer), and "Runs on this computer" when the desktop
  runs its own radio. DX cluster, POTA and SOTAwatch read "Runs on the Core".
- An older Core leaves the pages visible and disabled with "This Core needs an update for the logbook."

**Verification:** UI. `run-test.sh tst_setup_logbook_pages tst_setup_dialog_lazy_pages tst_setup_pages_fit_window
tst_station_catalog`; captures `look-dialog-setup-logbook-*`, on a tall and a short window.

**Execution note (advisory):** opus. Prerequisites Tasks 15 and 17.

- [ ] **Step 1:** Base page, Overview, Wavelog. **Step 2:** The other five; remove the old page. Commit.

## Task 19: On the air, Band map, alerts and panadapter colors

**Requirements:** Spec 8.3 (On the air, Band map, Alerts), 8.3 last paragraph, 11 (tuning permission).

**Files:**
- Create: `src/core/logbook/SpotRanking.{h,cpp}`, `src/gui/logbook/panels/{OnAirPanel,BandMapPanel,AlertsPanel}.{h,cpp}`
- Modify: `src/core/DxccColorProvider.{h,cpp}`, `src/gui/MainWindow.cpp` (spot labels and clicks)
- Test: `tests/tst_spot_ranking.cpp`, `tests/tst_logbook_on_air.cpp`, `tests/tst_dxcc_color_provider.cpp`

**Interfaces:**
- Consumes: `WorkedStatus`, `DxSpot`, `ContactInProgress`.
- Produces: `enum class SpotNeed { NewCountry, NewOnBand, NewForMode, NotConfirmed, Worked }`, `SpotNeed rank(...)`;
  alert rule JSON `{"id","name","calls","countries","bands","modes","needs","sound","on"}`.

**Acceptance:**
- Ranked in the order above and then newest first; a station spotted by several sources is one row. Logging a contact
  changes its row and panadapter label without a restart, also when it was logged on the phone.
- Clicking a spot tunes the slice through the existing permission check and fills the form. When the slice may not be
  tuned nothing is filled and the existing reason shows. A click never turns the beam.
- An alert fires once per station and band within 30 minutes, shows in the window and the Alert lamp, and has a sound
  only when chosen. **Next needed** goes to the best ranked spot on this band.
- 500 spots arriving in a second leave the window responsive: ranking runs on the worker.

**Verification:** Unit and UI. `run-test.sh tst_spot_ranking tst_logbook_on_air tst_dxcc_color_provider
tst_spot_overlay_render`; captures `look-logbook-dx-chase`.

**Execution note (advisory):** opus. Prerequisite Task 11.

- [ ] **Step 1:** Ranking and colors. **Step 2:** Panels and alerts. Commit.

## Task 20: Sending spots, parks and summits by name

**Requirements:** Spec 7 (Spots, DX cluster, POTA, SOTAwatch), 16; acceptance row 9.

**Files:**
- Create: `src/core/logbook/{SpotSender,SummitList,ParkNames}.{h,cpp}`, `src/gui/logbook/SendSpotDialog.{h,cpp}`
- Modify: `src/core/SpotSourceHost.{h,cpp}` and the spot model (park and summit references in cluster comments),
  `src/gui/setup/logbook/SpotsPage.cpp`, `src/core/logbook/LogbookService.cpp`
- Test: `tests/tst_spot_sender.cpp`, `tests/tst_park_summit_names.cpp`, `tests/tst_spot_source_host.cpp`

**Interfaces:**
- Consumes: `DxClusterClient::sendCommand`, `PotaClient`.
- Produces: `{"type":"spot","call","hz","comment","to":["cluster"]}` answers `{"results":[{"to":"cluster","ok":true,
  "text":""}]}`; `QString SpotSender::clusterLine(call, hz, comment)` giving `DX 14250.0 K1ABCD comment`;
  `QString pageDetails(kind, call, hz, mode, reference, comment)` for POTA and SOTAwatch; and
  `{"type":"service","service":"pota|sota","do":"places","country":"K","after":"<reference>"}`, which answers pages of
  `[reference, name, lat, lon]` for a whole country, so a phone never sends where it is.

**Acceptance:**
- The dialog shows the exact line and sends only on its **Send** press. Outside an amateur band, 31 characters of
  comment, a line break, a semicolon-separated command or a control character in the callsign or comment is refused.
- Cluster connected, not connected, and dropped while sending each give their own result. The Core sends it with every
  window closed.
- POTA and SOTAwatch: the button copies the details and opens the program's own page on this device. The dialog says
  "Copied. Paste it on the POTA page." and never says a spot was sent. The address is https and fixed in the code.
- "K1ABCD on US-0001" or "W1/AM-001" in a cluster comment shows the park or summit on the spot. "SOTAwatch spots" in
  Setup is visible, off and disabled with "SOTAwatch has not given NereusSDR permission yet."
- Park names, positions and grids come from POTA's public list, `https://pota.app/all_parks_ext.csv` (columns
  `reference,name,active,entityId,locationDesc,latitude,longitude,grid`), fetched by the Core at most once in 30 days
  and kept on disk; a damaged or partial file leaves the old one in use. Summit names come from the summits file the operator downloads and picks in Setup; a damaged or 200 MB file is
  refused and the old list stays.

**Verification:** Integration with a stand-in cluster. `run-test.sh tst_spot_sender tst_park_summit_names
tst_spot_source_host tst_pota_client`; a test asserts no source file under `src/` or `ios/` requests a sota.org.uk
address other than opening the page.

**Execution note (advisory):** opus. Prerequisite Task 19. Longpath's `PotaParkInfoClient` and `SotaGipfel` may be
ported under the attribution rules.

- [ ] **Step 1:** Sender, dialog and result words. **Step 2:** References and names. Commit.

## Task 21: Contacts from WSJT-X

**Requirements:** Spec 7 (WSJT-X), 10; acceptance row 9.

**Files:**
- Create: `src/core/logbook/WsjtxLogging.{h,cpp}`, `src/gui/logbook/panels/WsjtxPanel.{h,cpp}`
- Modify: `src/core/WsjtxClient.{h,cpp}`, `src/gui/setup/logbook/WsjtxPage.cpp`, `src/gui/MainWindow.cpp`
- Test: `tests/tst_wsjtx_logging.cpp`, `tests/tst_wsjtx_decoder.cpp`

**Interfaces:**
- Consumes: `LogbookAccess::apply`, Task 4 dupes.
- Produces: `struct WsjtxLogged { QString id; LogEntry entry; }`, signal `WsjtxClient::contactLogged(WsjtxLogged)`.
  Layout, from WSJT-X `Network/NetworkMessage.hpp`, big-endian, magic `0xadbccbda`, schema 2 or 3, then type:
  type 5 after Id: Date & Time Off (QDateTime), DX call, DX grid, Tx frequency Hz (quint64), Mode, Report sent, Report
  received, Tx power, Comments, Name, Date & Time On (QDateTime), Operator call, My call, My grid, Exchange sent,
  Exchange received, ADIF Propagation mode; all others utf8. Type 12 after Id: one utf8 ADIF file with header.
  Extra bytes at the end are allowed; unknown types are ignored. The implementer rereads the file in `refs/`.

**Acceptance:**
- Type 5 and type 12 for the same contact save one contact, whichever comes first and when only one comes.
- Truncation at every byte of a valid type 5 packet, a text length of 4 GB, magic wrong, schema 1 and schema 9, and an
  8 MB datagram: no contact, no crash, one quiet log line.
- Option on: logged by itself, and the callsign being typed is untouched. Option off, or the same station, band and mode
  within 10 minutes: held under **Waiting for you** with Log it and Skip. Held contacts survive a restart.
- With no Core connection the contact goes to the outbox like any other.
- WSJT-X silent for 60 seconds after having been heard gives NotHeard with what to check. Never heard is "Not heard
  yet", not a problem.
- Several NereusSDR windows on one computer hearing the same packet log it once: the contact's `uid` is derived from the
  callsign, start time, band and mode with the Task 2 namespace.

**Verification:** Untrusted network input: decoder cases first. `run-test.sh tst_wsjtx_logging tst_wsjtx_decoder
tst_wsjtx_spot_settings`; capture `look-logbook-digital`.

**Execution note (advisory):** opus. Facts from WSJT-X (GPL-3) are cited; copied code would need its header.
Prerequisite Task 11; parallel with Tasks 19 and 20.

- [ ] **Step 1:** Reader. **Step 2:** Logging, holding, panel, page. Commit.

## Task 22: Awards

**Requirements:** Spec 8.3 (Awards), 7 (Confirmations); acceptance row 12.

**Files:**
- Create: `src/core/logbook/Awards.{h,cpp}`, `src/gui/logbook/panels/AwardsPanel.{h,cpp}`,
  `tests/data/logbook/{awards.adi,awards-expected.json}`
- Test: `tests/tst_awards.cpp`, `tests/tst_awards_panel.cpp`

**Interfaces:**
- Consumes: derived columns, `LogTablePanel::showFilter`.
- Produces: `enum class Award { Dxcc, States, CqZones, Continents, Grids, Wpx, Iota, Counties, Parks, Summits }`;
  `AwardResult awards(LogbookStore&, Award, const AwardFilter&)` with rows `{key, name, worked, confirmed, byBand,
  byModeGroup}` and totals; `QStringList needed(...)`; `QString wpxPrefix(const QString& call)`. Awards are computed by
  SQL grouping, never by loading contacts. The Swift side (Task 33) reproduces `awards-expected.json`.

**Acceptance:**
- `awards.adi` is 60 invented contacts whose expected results were worked out by hand and explained line by line in the
  JSON: a WAE-only entity counts as its DXCC parent; a portable prefix; a maritime mobile station counts for no country;
  a deleted contact; paper only, LoTW only, eQSL only and QRZ only; one state worked on two bands; Alaska and Hawaii; DC
  counted as Maryland; two grids on one contact (VUCC_GRIDS).
- WPX prefixes for N8ABC, WB2ABC, DL2020ABC, 9A1A, LX2/W1AAA, W1AAA/7, RAEM and PA/N8AAA match CQ's published rules,
  read at cqwpx.com and cited.
- Only DXCC, States and Zones exclude eQSL and QRZ confirmations; the panel says so on those three.
- "Only what is needed" for a band lists the missing entities. Every figure opens its contacts.

**Verification:** Unit and UI. `run-test.sh tst_awards tst_awards_panel`; capture `look-logbook-awards`.

**Execution note (advisory):** opus. QLog's award code is a reference for behavior. Prerequisite Task 12.

- [ ] **Step 1:** Hand-worked cases, then the engine. **Step 2:** Panel. Commit.

## Task 23: Statistics

**Requirements:** Spec 8.3 (Statistics); acceptance row 12.

**Files:**
- Create: `src/core/logbook/LogStatistics.{h,cpp}`, `src/gui/logbook/panels/StatisticsPanel.{h,cpp}`,
  `tests/data/logbook/statistics-expected.json`
- Test: `tests/tst_log_statistics.cpp`

**Interfaces:**
- Consumes: Task 4, `GreatCircle`, `LogTablePanel::showFilter`.
- Produces: `StatisticsResult statistics(LogbookStore&, const LogFilter&)`: by hour of day, band, day, year, mode,
  country, and distance groups with the farthest contact, each entry carrying the `LogFilter` that opens it.

**Acceptance:**
- Results for `invented.adi` equal the hand-checked JSON. The sum of each breakdown equals the filtered count, with
  "Not known" for contacts lacking that detail. Opening any figure shows exactly that many contacts.
- An empty log shows "No contacts yet", not zeros in every chart.

**Verification:** Unit and UI. `run-test.sh tst_log_statistics`; capture `look-logbook-stats`, checked at the narrowest
usable width for clipped labels.

**Execution note (advisory):** opus. Prerequisite Task 12; parallel with Tasks 22 and 24.

- [ ] **Step 1:** Totals, then the panel. Commit.

## Task 24: Check log and confirmations

**Requirements:** Spec 8.3 (Check log, Confirmations), 7 (Confirmations).

**Files:**
- Create: `src/core/logbook/{LogChecks,Confirmations}.{h,cpp}`, `src/gui/logbook/CardPicture.{h,cpp}`,
  `src/gui/logbook/panels/{CheckLogPanel,ConfirmationsPanel}.{h,cpp}`
- Test: `tests/tst_log_checks.cpp`, `tests/tst_confirmations.cpp`

**Interfaces:**
- Consumes: Task 4, `ContactFields`, `CtyDatParser`.
- Produces: `struct LogProblem { QUuid uid; QString rule; QString words; std::optional<ContactChange> fix; }`,
  `QVector<LogProblem> nextProblems(LogbookStore&, qint64 afterId, int limit)`; `applyConfirmations(source, records)`
  used by Tasks 25 to 27, which matches a record to one contact by callsign, band, mode group and 30 minutes and sets
  only that service's received fields. "It's fine" is stored by `uid`, rule and `rev`.

**Acceptance:**
- One invented contact for each rule in spec 8.3, and a clean log that gives none. "Wrong country" is not raised when the
  operator corrected it. **Fix** is offered only where the answer is certain (band from frequency); **Fix all** is one
  undoable group. A changed contact is checked again after "It's fine".
- A confirmation with no match, or two possible matches, changes nothing and is listed. The same file applied twice
  changes nothing the second time.
- "Who to ask" lists contacts that would count and are not confirmed. **Ask all** marks cards requested and offers the
  addresses; it sends nothing. A card picture renders in three designs as PNG, 1650 x 1050, from plain text only.

**Verification:** Unit and UI. `run-test.sh tst_log_checks tst_confirmations`; captures `look-logbook-check` and the
three cards.

**Execution note (advisory):** opus. Prerequisite Task 12.

- [ ] **Step 1:** Checks. **Step 2:** Confirmations and cards. Commit.

## Task 25: The QRZ logbook

**Requirements:** Spec 7 (QRZ logbook), 8.3 (Your QRZ logbook), 16; acceptance row 9.

**Files:**
- Create: `src/core/logbook/QrzLogbook.{h,cpp}`, `src/gui/logbook/panels/QrzLogbookPanel.{h,cpp}`
- Modify: `src/gui/setup/logbook/QrzPage.cpp`, `src/core/logbook/LogbookService.cpp`
- Test: `tests/tst_qrz_logbook.cpp`

**Interfaces:**
- Consumes: `ServiceQueue`, `ServiceHttp`, `applyConfirmations`, `ImportPlan`.
- Produces: `QrzLogbook : LogService`, id `qrzLogbook`; requests `compare` and `bringIn`. Facts from
  `refs/qrz-logbook-facts.md`: `https://logbook.qrz.com/api`, form fields KEY, ACTION (INSERT, FETCH, STATUS), OPTION
  (`MAX:`, `AFTERLOGID:`, `MODSINCE:`, `STATUS:CONFIRMED`, `TYPE:ADIF`), replies `RESULT`, `REASON`, `LOGID`, `COUNT`.

**Acceptance:**
- An accepted contact is marked sent with its QRZ number. "Unable to add QSO to database: duplicate" counts as sent.
  Another refusal is listed and the next contact goes.
- The reply's ADIF contains `&` and `=` unescaped; a contact whose comment has both comes back whole. A fetch that stops
  halfway applies nothing and does not move the resume position.
- Nightly confirmations set QRZ's own received fields only. **Compare** changes nothing by itself; **Bring in** is one
  undoable group. Setup says corrections and deletions are not sent to QRZ.
- Key refused and subscription ended give their own words. Turning it on asks whether to start from today or send older
  contacts, with the count.

**Verification:** Integration with `FakeHttpService`. `run-test.sh tst_qrz_logbook`; capture of the panel.

**Execution note (advisory):** opus. Longpath's `QrzLogbookFetcher` and `QrzLogbookUploader` may be ported with
attribution. Prerequisites Tasks 18 and 24, and the controller's QRZ facts.

- [ ] **Step 1:** Client. **Step 2:** Nightly work, compare, panel. Commit.

## Task 26: eQSL

**Requirements:** Spec 7 (eQSL), decision 11; acceptance row 9.

**Files:**
- Create: `src/core/logbook/EqslService.{h,cpp}`
- Modify: `src/gui/setup/logbook/EqslPage.cpp`, `src/core/logbook/LogbookService.cpp`
- Test: `tests/tst_eqsl_service.cpp`

**Interfaces:**
- Consumes: `ServiceQueue`, `ServiceHttp`, `applyConfirmations`, the location map.
- Produces: `EqslService : LogService`, id `eqsl`. Form posts to `https://www.eqsl.cc/qslcard/ImportADIF.cfm` and
  `DownloadInBox.cfm` (`RcvdSince` as `YYYYMMDDHHMM`), nickname in `APP_EQSL_QTH_NICKNAME`.

**Acceptance:**
- Off until turned on; turning it on asks from today or older contacts, with the count. No request carries the password
  in its address.
- "Result: 1 out of 1 records added" is sent. A three-contact reply with one "Bad record: Duplicate" and one other bad
  record marks two sent and lists one. A page without a "Result:" line is BadAnswer and nothing is marked sent.
- The inbox answers with a page linking to the file; only a link on the same https host is followed. An empty inbox is
  success. The since time moves only after the file is applied.
- An eQSL confirmation is shown and counts for no DXCC, State or Zone. A location without a nickname sends nothing and
  says so.

**Verification:** Integration with `FakeHttpService`. `run-test.sh tst_eqsl_service`.

**Execution note (advisory):** opus. Prerequisite Task 24; parallel with Tasks 25 and 27.

- [ ] **Step 1:** Service, page wiring and tests. Commit.

## Task 27: LoTW

**Requirements:** Spec 7 (LoTW), 10, 16; acceptance row 9.

**Files:**
- Create: `src/core/logbook/{LotwService,TqslRunner}.{h,cpp}`, `tests/fakes/fake_tqsl.cpp`
- Modify: `src/gui/setup/logbook/LotwPage.cpp`, `src/gui/MainWindow.cpp` (the desktop part runs in the window),
  `src/core/logbook/LogbookService.cpp` (`lotw` requests `take`, `report`, `since`)
- Test: `tests/tst_lotw_service.cpp`, `tests/tst_tqsl_runner.cpp`

**Interfaces:**
- Consumes: `LogbookAccess::ask`, `SignInStore::forDesktop`, `applyConfirmations`.
- Produces: `TqslRunner::find()` (the usual install places on Mac, Windows and Linux, and a chosen path),
  `locations()`, `sign(QByteArray adif, QString location, done(TqslOutcome))` running
  `tqsl -a compliant -d -u -x -l <location> <file>` with `QProcess` arguments, never through a shell.
  `{"service":"lotw","do":"take"}` lends up to 500 contacts of one location for 15 minutes with a lease id;
  `{"do":"report","lease","outcome"}` settles it.

**Acceptance:** With `fake_tqsl` printing the last line `Final Status: <text> (<code>)`:
- Code 0 marks the lot sent. 8 (all duplicates) marks it sent. 9 (some duplicates) marks it sent and says so. 1, 2, 3, 4,
  5, 6, 7, 10 and 11 mark none and each has plain words. An exit status that differs from the printed code, no final
  line, a crash, or no end within 5 minutes marks none.
- An expired certificate gives CertificateExpired with "Renew it in TQSL." TQSL absent gives ProgramMissing and
  **Choose…**. Two computers with TQSL never sign the same contact at once; a lease that runs out is lent again.
- The temporary file is readable only by the user and is removed in every case.
- Confirmations: `https://lotw.arrl.org/lotwuser/lotwreport.adi` with `qso_query=1`, `qso_qsl=yes`, `qso_qslsince`. A
  file without its end-of-header mark, or a sign-in page with status 200, is a failure. `APP_LoTW_LASTQSL` is saved only
  after the whole file is applied. The address, which holds the password by LoTW's design, appears in no log.
- Daily, one request at a time. A location set to **Do not send** is never lent.

**Verification:** Integration with the stand-in program and server. `run-test.sh tst_lotw_service tst_tqsl_runner`.
Pending: a real certificate, in Task 37. Windows and Linux paths not yet seen by a compiler here.

**Execution note (advisory):** opus. Prerequisite Task 24.

- [ ] **Step 1:** Runner. **Step 2:** Lending, reporting, confirmations, page. Commit.

## Task 28: Contests

**Requirements:** Spec 8.3 (Contest), 8.4 (Cabrillo); acceptance row 13.

**Files:**
- Create: `src/core/logbook/{Contests,Cabrillo}.{h,cpp}`, `src/gui/logbook/panels/ContestPanel.{h,cpp}`,
  `resources/contest/sections.json`, `tests/data/logbook/{cqww.adi,cqww.cbr,fieldday.adi,fieldday.cbr}`
- Test: `tests/tst_contests.cpp`, `tests/tst_cabrillo.cpp`

**Interfaces:**
- Consumes: `ContactInProgress::setContest`, Task 4 dupes.
- Produces: `ContestScore score(LogbookStore&, const QString& contestId)` (contacts, points, multipliers by band, rate
  for 10 and 60 minutes, dupes); `QByteArray cabrillo(const CabrilloHeader&, contacts)`. Contacts carry CONTEST_ID,
  STX, SRX, STX_STRING, SRX_STRING.

**Acceptance:**
- CQ World Wide (rules at cqww.com, 2026): another continent 3 points; another country on the same continent 1, or 2
  between North American countries; own country 0 but it counts as a multiplier. Zones and countries, WAE entities
  included, count once per band. 1,000 points with 30 zones and 70 countries is 100,000. Exchange: report and zone.
- ARRL Field Day (arrl.org, 2026): phone 1, CW and digital 2; power multiplier 1, 2 or 5; bonus points typed by the
  operator are added after it; one contact per station per band per mode group. Exchange: class and section, such as
  "3A CT", with only listed sections or DX accepted.
- A dupe shows, scores 0 and stays in the log. Serial numbers never repeat after a restart. A contest started on one
  computer continues on another.
- Cabrillo 3.0: first line `START-OF-LOG: 3.0`, last `END-OF-LOG:`, contacts in time order, frequency in kHz, modes CW,
  PH, FM, RY and DG, date `yyyy-mm-dd`, time `nnnn`. Both sample files match byte for byte. A name with non-Latin
  letters is written in a form the format allows, and the operator is told.

**Verification:** Unit and UI. `run-test.sh tst_contests tst_cabrillo`; capture `look-logbook-contest`.

**Execution note (advisory):** opus. The implementer rereads both rules pages (through the controller) before writing
scores. Prerequisite Task 12.

- [ ] **Step 1:** Scoring with worked examples. **Step 2:** Cabrillo. **Step 3:** Panel. Commit.

## Task 29: Parks and summits, and their files

**Requirements:** Spec 8.3 (Parks and summits), 8.4; acceptance row 13.

**Files:**
- Create: `src/core/logbook/Activations.{h,cpp}`, `src/gui/logbook/panels/ParksPanel.{h,cpp}`,
  `tests/data/logbook/{pota.adi,sota.csv}`
- Modify: `src/core/logbook/LogFiles.{h,cpp}`
- Test: `tests/tst_activations.cpp`, `tests/tst_log_files.cpp`

**Interfaces:**
- Consumes: Task 20 names and spot dialog, `ContactInProgress::setLocation`.
- Produces: `ActivationProgress progress(LogbookStore&, const QString& activationId)`;
  `LogFiles::writePota(...)`, `writeSotaCsv(...)`; activation JSON `{"id","program":"POTA|SOTA","reference","startUtc",
  "endUtc","grid"}`.

**Acceptance:**
- POTA: 10 contacts in one UTC day completes; the same station again on another band or mode counts, a dupe does not.
  Crossing 00:00 UTC starts a new count, and the panel says so an hour before. SOTA: 4 different stations.
- Park to park and summit to summit mark both references. Two parks at once writes one POTA file for each.
- The POTA file has STATION_CALLSIGN or OPERATOR, CALL, QSO_DATE, TIME_ON, BAND, MODE and SUBMODE, plus MY_SIG,
  MY_SIG_INFO, SIG and SIG_INFO where known, with the name POTA's page asks for. The SOTA file matches
  `refs/sota-csv-facts.md`. Both equal the sample files byte for byte.
- **Spot myself** uses Task 20's dialog with the operator's own callsign. Hunted counts match a hand-checked list.

**Verification:** Unit and UI. `run-test.sh tst_activations tst_log_files`; capture `look-logbook-parks`.

**Execution note (advisory):** opus. Prerequisites Tasks 12 and 20, and the controller's SOTA facts.

- [ ] **Step 1:** Progress. **Step 2:** Files. **Step 3:** Panel. Commit.

## Task 30: The phone's copy of the log

**Requirements:** Spec 9 (first paragraph), 5.1 to 5.4, 9.4 (copy again); acceptance rows 3 and 4 on the phone.

**Files:**
- Create: `ios/NereusKit/Sources/NereusModels/{LogContact,LogChanges,LogFilter,CallsignCountry}.swift`,
  `ios/NereusKit/Sources/NereusMirror/{LogbookCopy,LogbookClient}.swift`,
  `ios/NereusKit/Sources/NereusKitTesting/FakeStation+Logbook.swift`
- Modify: `ios/NereusKit/Package.swift` (`linkedLibrary("sqlite3")`),
  `ios/NereusKit/Sources/NereusLink/LinkFeatures.swift` (`"logbook": 2`),
  `ios/THIRD-PARTY.md` and the notices screen (`cty.dat`), the project generator (bundle `cty.dat` and the map outlines)
- Test: `ios/NereusKit/Tests/NereusModelsTests/{CallsignCountryTests,LogIdentityTests}.swift`,
  `ios/NereusKit/Tests/NereusMirrorTests/{LogbookCopyTests,LogbookClientTests}.swift`

**Interfaces:**
- Consumes: Task 6 messages, the shared files `wire-cases.json`, `merge-cases.json`, `identity-cases.json`,
  `country-cases.json`.
- Produces:
  ```swift
  public actor LogbookCopy {
      public init(url: URL) throws
      public func apply(_ set: ChangeSet) throws -> ApplyResult      // copy and outbox in one transaction
      public func page(_ filter: LogFilter, sort: LogSort, offset: Int, limit: Int) throws -> LogPage
      public func contact(_ uid: UUID) throws -> LogContact?
      public func worked(call: String, band: String, modeGroup: String, now: Date) throws -> WorkedStatus
      public func outboxCount() throws -> Int
  }
  @MainActor @Observable public final class LogbookClient {
      public enum State: Equatable, Sendable { case offline, needsCoreUpdate, ready }
      public private(set) var state: State; public private(set) var waiting: Int; public private(set) var questions: Int
      public func save(_ set: ChangeSet) async throws -> ApplyResult
      public func undo(_ group: UUID) async throws -> ApplyResult
      public func lookup(_ call: String) async throws -> StationRecord?
      public func photo(_ call: String) async throws -> Data?
      public func answer(_ question: UUID, _ answer: QuestionAnswer) async throws
      public func service(_ request: ServiceRequest) async throws -> ServiceStatus
      public func copyAgain() async throws
  }
  ```

**Acceptance:**
- The four shared files give the same results in Swift as in C++.
- The file and its `-wal` and `-shm` companions carry `completeUntilFirstUserAuthentication`. Each Core has its own copy.
- A save returns in under 100 ms with 100,000 contacts. A lost reply sends once; a restart keeps the outbox; a snapshot
  cut at any page leaves the old copy; **Copy the log again** replaces only when complete and keeps unsent changes.
- An older Core: `needsCoreUpdate`, contacts are still saved and wait, with "This Core needs an update for the logbook."
- A damaged or full file: `save` throws and nothing is reported as logged.

**Verification:** Unit and link. `ios/scripts/swift-test.sh --filter LogbookCopyTests` and the other three suites;
`python3 scripts/verify-ios-provenance.py`.

**Execution note (advisory):** opus. No third-party package. Prerequisite Task 9 (Core requests). Can run beside Tasks
22 to 29 in a worktree: it shares no source file with them.

- [ ] **Step 1:** Models and shared cases. **Step 2:** Copy and outbox. **Step 3:** Client and fake station. Commit.

## Task 31: iPhone: the Logbook in Tools

**Requirements:** Spec 9.1, 9.5; decisions 7 and 10; acceptance row 16.

**Files:**
- Create: `ios/NereusApp/Logbook/{LogbookPage,ContactsList,StationPage,ContactEditor,ChangesPage,QuestionPage,
  LogbookModel}.swift`
- Modify: `ios/NereusApp/Tools/StationToolList.swift` (`logbook`, always listed), `ios/NereusApp/App/{ToolsTab,AppTab}.swift`
  (page and amber dot), `src/core/session/StationCatalog.cpp` (the `logbook` tool row)
- Test: `ios/NereusApp/Tests/{LogbookPagesTests,LogbookPagesShotTests}.swift`

**Interfaces:**
- Consumes: `LogbookClient`, `LogbookCopy`.
- Produces: `LogbookModel` (app-wide, one per Core), `ToolsTab.Page.logbook`, `StationPage(call:)`,
  `LogbookPage` segments Contacts, Activate, Awards and Map (the last three filled by Task 33).

**Acceptance:**
- One box: typing filters the log; a callsign shaped entry offers "Look up W1ABCD on QRZ" whether worked or not. The
  station page shows what QRZ knows, photo, heading, beam control and earlier contacts; one button fills blank details.
- Edit, delete, undo and the list of changes. Undo that is refused shows the reason.
- Offline: everything but QRZ, spots, beam and answers works, and those are disabled with "No signal" or "Core offline".
  A contact logged offline gets its QRZ details when the connection returns, blanks only.
- With a Wavelog question waiting: amber dot on Tools, "1 question" on the row, a line at the top of the Logbook,
  **Needs you** on the contact. In every arrangement of the radio screen a question arriving presents nothing: the test
  counts presentations and compares the screen before and after. New contacts from Wavelog show nothing at all.
- Dynamic Type at its largest accessibility size, VoiceOver names, and no word "nil" or "Optional" on any screen.

**Verification:** UI and unit in the simulator. Suites `LogbookPagesTests` and `LogbookPagesShotTests` on iPhone 17 and
iPhone 17e, pictures read beside the mockup; `run-test.sh tst_station_catalog`.

**Execution note (advisory):** opus. Prerequisite Task 30.

- [ ] **Step 1:** Model, list and station page. **Step 2:** Edit, changes, questions, dot. Commit.

## Task 32: iPhone: the LOG button, the entry sheet and settings

**Requirements:** Spec 9.2, 9.4; decision 9; acceptance rows 15 and 16.

**Files:**
- Create: `ios/NereusApp/Logbook/{LogButton,LogButtonPlace,EntrySheet,LogbookSettingsPage}.swift`
- Modify: `ios/NereusApp/Main/MainScreen.swift`, `ios/NereusApp/Band/BandButtonColumn.swift` (a LOG row sideways),
  `ios/NereusApp/Setup/{SetupTree,SetupRouter,SetupSplitView}.swift` (`logbook`), the phone settings store
- Test: `ios/NereusApp/Tests/{LogButtonTests,LogButtonShotTests,EntrySheetTests,LogbookSettingsTests}.swift`

**Interfaces:**
- Consumes: `LogbookModel`, `PttButton`, `VoiceButton`, `BandColumnLayout`, `BandOpenGate`.
- Produces: `LogButtonPlace.frame(for: LogButtonInputs) -> CGRect`, a pure function of screen size, insets, sideways,
  thumbwheel, VOICE shown, PTT place, open menus and meters. Phone settings `logButtonShown` (on), `logStaysOpen` (on),
  `logFromHere` (off), `logSuggestNearby` (off), `logPanelShown` (on, iPad).

**Acceptance:**
- Upright: just past VOICE, or in VOICE's place when VOICE is off. With the thumbwheel: the row above it. Sideways: a row
  in the +RX, BAND and ANT block, which grows to 9 buttons and still fits an iPhone 17e with 8 and 9 rows and 2 columns.
- A table test over every phone size, both rotations, thumbwheel on and off, VOICE on and off, one to four flags, keyed
  and not, Roundtable strip open and not: LOG intersects no tuning area, PTT, VOICE, zoom, recorder strip or transmit
  meter. With LOG off, every other control is exactly where it is today.
- The sheet fills frequency, band and mode from the transmit slice, keeps PTT in reach, stays open for the next contact
  unless turned off, and **Another radio** sets band, frequency and mode by hand. Opening, closing or logging calls no
  transmit function; the test's transmit fake records none.
- Settings groups are marked **This phone** and **Core**. The Core's switches send a service request and show the reason
  when they cannot. A Core sign-in is typed once and never shown again. Location is asked for only when `logFromHere`
  or `logSuggestNearby` is turned on, and only the grid is saved.

**Verification:** UI. The four suites on iPhone 17, 17e and 18 Pro Max, and the existing `MainScreenTests`,
`MainScreenShotTests`, `DialTests` and `BandButtonColumnTests`. Pictures of every arrangement read.

**Execution note (advisory):** opus. Touches the screen that transmits; PTT's code is not changed. Prerequisite Task 31.

- [ ] **Step 1:** Placement function and its table. **Step 2:** Button, sheet, settings. Commit.

## Task 33: iPhone: Activate, Awards and Map

**Requirements:** Spec 9.1; acceptance row 12 on the phone.

**Files:**
- Create: `ios/NereusApp/Logbook/{ActivatePage,AwardsPage,LogMapPage}.swift`,
  `ios/NereusKit/Sources/NereusModels/{LogAwards,LogActivations,LogMapGeometry}.swift`
- Test: `ios/NereusKit/Tests/NereusModelsTests/{LogAwardsTests,LogActivationsTests}.swift`,
  `ios/NereusApp/Tests/{LogStudyTests,LogStudyShotTests}.swift`

**Interfaces:**
- Consumes: `LogbookCopy`, `awards-expected.json`, `pota.adi`, `sota.csv`, `resources/maps/*.json`.
- Produces: `LogAwards.result(_:in:)`, `LogActivations.progress(_:)`, `LogActivations.file(_:) -> URL`.

**Acceptance:**
- Awards equal `awards-expected.json`. The POTA and SOTA files equal the desktop's, byte for byte.
- Progress toward 10 contacts or 4 different stations, then **Finish** and the share sheet with the file.
- **Spot myself** sends to the cluster through the Core, and for POTA or SOTA copies the details and opens the page.
- Nearby parks and summits appear only with the setting on, are worked out on the phone from Task 20's `places` for
  the operator's whole country, kept on the phone, and the phone's position is in no request (the fake station checks every one).
- With no signal all three pages work, map included.

**Verification:** Unit and UI. The four suites; pictures read beside the mockup.

**Execution note (advisory):** opus. Prerequisites Tasks 22, 29 and 31.

- [ ] **Step 1:** Models against the shared files. **Step 2:** Pages. Commit.

## Task 34: iPad

**Requirements:** Spec 9.3; acceptance rows 14 to 16.

**Files:**
- Create: `ios/NereusApp/iPad/{LogPanel,LogCard,LogbookSplit}.swift`
- Modify: `ios/NereusApp/iPad/{AppletColumn,FrontPanelColumns,IPadLayout}.swift`, `ios/NereusApp/Main/MainScreen.swift`,
  `ios/NereusApp/Logbook/{LogbookPage,AwardsPage,LogMapPage}.swift`
- Test: `ios/NereusApp/Tests/{IPadLogbookTests,IPadLogbookShotTests}.swift`

**Interfaces:**
- Consumes: Tasks 31 to 33.
- Produces: the applet `log` in the right column, with LOG under ATT.

**Acceptance:**
- On its side: Log panel in the right column; with the column hidden LOG opens a card over the band. Upright: the panel
  sits under the S-meter and logging opens a card above the keyboard. The card covers neither PTT nor the frequency.
- The page: list and station side by side, sorting, arrow keys, multi-select and sharing. Awards drawn large. A map dot
  opens its contact beside the map.
- External keyboard: Return logs, Escape clears, Tab goes through the fields, Command-F searches, arrows move in the
  list. None of them reaches a transmit control.
- In a narrow shared window the app uses the phone arrangement and LOG follows Task 32's rules.

**Verification:** UI. Both suites on iPad mini (A20 Pro), iPad Air 11-inch (M4) and iPad Pro 13-inch (M5), both ways up,
and the existing `IPadLayoutTests` and `IPadShotTests`. Pictures read beside the mockup.

**Execution note (advisory):** opus. Prerequisite Task 33.

- [ ] **Step 1:** Panel and card. **Step 2:** Split page, keyboard, large awards and map. Commit.

## Task 35: Speed with a large log

**Requirements:** Spec 12; acceptance row 17 (software part).

**Files:**
- Create: `tests/bench/logbook_bench.cpp` (excluded from `all`, not in ctest), `docs/development/logbook-speed.md`
- Modify: whatever a missed target needs

**Interfaces:**
- Consumes: everything before it, and `make_invented_log.py --contacts 100000`.
- Produces: a table of measured times, with the machine and the build named.

**Acceptance:**
- On this Mac: key press in the form under 50 ms, filter or search under 200 ms, save under 100 ms, window open under
  1 second, awards and statistics each under 1 second, a contact on another connected device under 5 seconds. In the
  simulator: phone search under 300 ms.
- Importing 100,000 contacts and comparing them with the stand-in Wavelog while the audio tests' paced source runs
  changes neither its late count nor the connection thread's longest wait beyond a run without them.
- The snapshot of 100,000 contacts to a new device finishes and can be interrupted and resumed as Task 7 says.
- Times for the Raspberry Pi 5 and the oldest iPhone are left blank and marked pending Task 37.

**Verification:** One measured run on the finished revision, under the load gate with nothing else building.

**Execution note (advisory):** opus. Tell the controller before the audio run. Prerequisites Tasks 24, 29 and 34.

- [ ] **Step 1:** Measure, fix what misses, measure that again, write the table. Commit.

## Task 36: Guide, notices and documents

**Requirements:** Spec 4.3 (going back), 11, 17; the repository's documentation rules.

**Files:**
- Create: `docs/manual/22-logbook.md`
- Modify: `docs/manual/09-tools.md`, `CHANGELOG.md`, `docs/development/project-status.md`, `README.md`, the iPhone guide,
  `docs/architecture/overview.md`, `packaging/third-party-licenses/README.md`, support bundle documentation

**Interfaces:**
- Consumes: the finished work.
- Produces: the guide the Logbook's Help opens.

**Acceptance:**
- The guide covers logging, corrections and undo, backups and restoring, each service's setup in the order the screens
  ask, the Wavelog key's five permissions, the first look, questions, contests, parks and summits, and the phone.
- It says: an older version cannot open the upgraded log, where the dated copy is and how to go back; corrections and
  deletions are not sent to QRZ, eQSL or LoTW; POTA and SOTAwatch spots are finished on their own pages, and why.
- A support bundle made with an invented log and sign-ins holds counts and error kinds and none of the invented
  callsigns, names or words (`tests/tst_logbook_support_bundle.cpp`).
- Every picture uses the invented log.

**Verification:** `run-test.sh tst_logbook_support_bundle`; `python3 scripts/check-third-party-licenses.py`,
`python3 scripts/verify-provenance-sync.py`, `python3 scripts/verify-test-registration.py`.

**Execution note (advisory):** sonnet for the documents; opus for the support bundle test. Prerequisite Task 34.

- [ ] **Step 1:** Support bundle test. **Step 2:** Guide and documents. Commit.

## Task 37: On the real station, with JJ

**Requirements:** Acceptance rows 14 and 17 to 20.

**Files:**
- Create: `docs/architecture/2026-12-22-station-logbook-verification.md` (results only: no contacts, no addresses)

**Interfaces:**
- Consumes: the reviewed branch, a separately named Mac build, a new Core package version, a phone build.
- Produces: each row passed, failed or still pending, with who saw it.

**Acceptance:**
- Before installing, and each with JJ's yes: the Core's log and settings are copied to a new dated folder on the Pi, no
  earlier rollback copy is touched, the package now installed is kept, and the Mac build does not replace the installed
  application. JJ's existing profile is used.
- The Core upgrades JJ's log: the same number of contacts before and after, nothing queued to any service, and the
  dated copy exists. If not, the kept package and copy go back first and the cause is found second.
- Row 17: the Pi 5 and phone times. Receive audio while the whole log is compared: JJ listens and the drop count does
  not rise.
- Row 18: every computer closed; from the phone JJ logs, looks up a callsign and sees Wavelog receive a real contact.
- Row 19: flight mode, a real contact logged, the phone restarted, reconnected: it is on the Core once.
- Row 20: JJ reads **First look at both logs** for his own log and decides. Nobody else presses **Match the logs**.
- LoTW with his certificate, eQSL and QRZ logbook only if he turns them on, and a cluster spot only if he sends one.
- Every approved screen on the real desktop, iPhone and iPad, looked at by JJ.

**Verification:** Hardware, by JJ. A row nobody has seen stays pending and is reported so.

**Execution note (advisory):** the controller with JJ, not a subagent. Needs network, his sign-ins (typed by him) and
the Pi. Prerequisites: all other tasks, the whole-branch review and its one fix round.

- [ ] **Step 1:** Copies and installs. **Step 2:** The rows, in the order above. **Step 3:** Record and commit.

---

## Order and what can run together

1 → 2 → 3 → 4 → 5 → 6 → 7, one at a time: each rests on the one before. Then:

| After | Can run side by side |
| --- | --- |
| 5 | 8, beside 6 and 7 |
| 7 and 8 | 9, 10 and 14 |
| 10 | 12 and 13; 11 once 9 is in |
| 14 | 15, then 16 and 17, then 18 |
| 11 | 19 then 20; 21 |
| 12 | 22, 23, 24 and 28; then 25, 26 and 27; 29 after 20 |
| 9 | 30 then 31 then 32, beside the desktop panels |
| 22, 29 and 32 | 33 then 34 |
| 34 | 35, 36, then the review, then 37 |

`MainWindow.cpp`, `LogbookService.cpp`, `CMakeLists.txt` and `tests/CMakeLists.txt` are touched by many tasks. Two tasks
running together keep their additions in separate blocks and the controller merges them one at a time.

## Where each acceptance row is proved

| Spec row | Tasks | Spec row | Tasks |
| --- | --- | --- | --- |
| 1 | 2 | 11 | 5 |
| 2 | 3, 12 | 12 | 22, 23, 33 |
| 3 | 2, 30 | 13 | 12, 28, 29 |
| 4 | 7, 30 | 14 | 10 to 13, 17 to 34, 37 |
| 5 | 6, 7 | 15 | 32, 34 |
| 6 | 6, 8 | 16 | 31, 32, 34 |
| 7 | 14, 15 | 17 | 35, 37 |
| 8 | 16 | 18 | 9, 37 |
| 9 | 9, 14, 20, 21, 25, 26, 27 | 19 | 30, 37 |
| 10 | 8, 17 | 20 | 15, 37 |

## At the end

One whole-branch review and one fix round. The full test set runs once on GitHub when the pull request is marked ready.
Merging, releasing and installing on JJ's station are JJ's decisions.

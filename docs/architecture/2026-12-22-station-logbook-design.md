# The NereusSDR station logbook

December 22, 2026 · Approved by JJ Boyd, December 22, 2026

Build plan: [2026-12-22-station-logbook-plan.md](2026-12-22-station-logbook-plan.md)

## 1. Decision and goal

NereusSDR gets a full logbook in place of today's short list. It opens in one
window on the desktop, sits beside the receiver as panels, and works on iPhone
and iPad. The Core keeps the one master log. Every device keeps a copy, so
logging works with no connection. Wavelog, QRZ, eQSL and LoTW are kept in step
from there.

The logbook is finished when an operator can:

1. Log a contact from any device, connected or not, and see it on every other
   device.
2. Correct, delete, restore and undo from any device.
3. Look up any station on QRZ from any device with every computer closed.
4. Change a contact in Wavelog and see it here, or the reverse, and be asked
   only when both sides changed the same detail.
5. Work an evening of digital contacts, a contest, a park or a summit without
   a second logging program.
6. Lose a disk, a network or a password and lose no contact.

This is one design with one implementation plan. The build order in section 14
sets the sequence. It does not define smaller products.

## 2. Decisions and reasons

| # | Decision | Reason |
|---|---|---|
| 1 | The Core's log is the master. Devices hold copies. | One place settles order and disagreements. It is already how contacts travel today. |
| 2 | One logbook window with movable panels. Any panel can also sit in the main window. | One window holds a whole operating position, and an operator who wants only two panels beside the receiver gets that too. |
| 3 | The panels share one contact in progress. | Typing a callsign in the QSO Log panel, the QRZ panel or the logbook shows the same station in all three. |
| 4 | QRZ is part of logging. Lookups run on the Core. | One sign-in serves every device and works with the Mac off. |
| 5 | Wavelog is kept in step both ways, through its version 2 interface. | The version 1 interface can only add contacts. |
| 6 | The same detail changed on both sides is a question to the operator. Different details combine. | Choosing silently would lose somebody's correction. |
| 7 | Nothing from Wavelog opens over the phone's or iPad's radio screen. An amber dot on Tools and a line in the Logbook row say a question is waiting. | The radio screen belongs to operating. |
| 8 | Deletion can be reversed, and every change is recorded and can be undone. | A log is years of work. |
| 9 | The LOG button on the phone can be turned off, and moves clear of the tuning wheel, VOICE and PTT. | It must never be in the way of tuning or transmitting. |
| 10 | The five phone tabs stay as they are. The Logbook is a row in Tools. | The radio comes first on a phone. |
| 11 | eQSL sending starts off. | An existing log may hold years of contacts never sent to eQSL. Turning it on is a deliberate act. |
| 12 | The look is NereusSDR's own dark chrome. Other logbooks are studied for what operators need. | Own identity. Anything actually ported is attributed under the project's rules. |

### Approaches considered

| Approach | Benefit | Cost and decision |
|---|---|---|
| Extend the Core's SQLite log with stable contact identities, a change history and full synchronization | Builds on the working store, pairing and copies. Works offline. | **Selected.** Needs a database upgrade and a second version of the synchronization message. |
| Make Wavelog the master and NereusSDR a client | Less code for editing. | Rejected. Wavelog is optional, cannot be reached in the field, and has no "what changed since" request. |
| Port Longpath's logbook whole | Feature-rich starting point. | Rejected. It is single-computer, has no undo, and carries its own look. Individual parts may be ported with attribution. |

## 3. What exists today

The starting point is the combined development branch
`codex/combined-core-logbook-wdsp220`: one commit, `8c9e0bb76`, plus its
uncommitted Wavelog work. None of it is on `main`. The build begins by carrying
both onto a new branch from current `main`, leaving the original untouched.

| Part | Today | What changes |
|---|---|---|
| `src/core/LogbookStore` | SQLite, schema 1. A contact is identified by its exact ADIF text. Contacts can only be added. | Stable identities, changes, deletion, history (section 4). |
| `src/core/LogbookSync` | `logbook.exchange.v1` copies new contacts between a device and the Core. | A second version carries corrections, deletions and questions (section 5). |
| `src/core/wavelog/` | Sends new contacts and the radio's frequency and mode through Wavelog's version 1 interface, from the Core. | Version 2, both directions (section 6). |
| `src/gui/qrz/QrzClient` | QRZ lookups inside the desktop window. | Moves to the core library, and the Core runs it. |
| `src/gui/applets/QsoLogApplet` | QSO Log panel in the main window. | Joins the shared contact in progress. |
| `src/gui/LogbookDialog` | A basic list. | Replaced by the logbook window. |
| `src/gui/setup/WavelogPage` | One page under CAT & Network. | Replaced by the Logbook section in Setup. |
| `src/core/WsjtxClient` | Reads WSJT-X status and decodes only. | Also reads logged contacts. |
| `src/core/SpotSourceHost` | The Core runs the DX cluster, RBN and POTA spots. Each computer runs its own WSJT-X. | Reused. Adds SOTA spots and sending spots. |
| `ios/` | No logbook. | Section 9. |

**Existing logs carry over in place.** The upgrade never imports from a file
and never sends an existing contact to a service a second time.

## 4. The log database

### 4.1 Contacts

Schema 2. The complete ADIF record is still stored, including fields NereusSDR
does not understand, so nothing is lost on export.

| Table | Holds |
|---|---|
| `contacts` | `id` (local integer), `uid` (permanent identity), `rev` (current revision), `deleted_at`, searchable columns, the complete ADIF record |
| `changes` | Ordered history: `seq`, `uid`, `rev`, kind (add, edit, delete, restore), before and after of each changed field, time, device, source, `group_id`, `op_id`, and the group it undoes if any |
| `locations` | Station locations: name, callsign, grid, watts, antenna, park or summit |
| `service_state` | Per service and destination: last success, next attempt, last problem, resume position |
| `service_queue` | Per service: contact, action, attempts, last refusal |
| `wavelog_links` | Wavelog destination and contact number, matching `uid`, the values Wavelog last reported, and for a number no longer in use what they were |
| `questions` | Open and answered questions (section 5.4) |
| `views`, `alerts`, `activations`, `contest_sessions` | Saved views, alert rules, activations and contests |
| `outbox` | On a device: changes the Core has not confirmed |

Searchable columns cover callsign, UTC time, band, mode group, country, state,
zones, grid, station location, park and summit references, contest, and
confirmations, each indexed where a filter uses it.

**Identity.** A new contact gets a random UUID. A contact carried over from
schema 1 gets a UUID computed from its exact ADIF text (UUID version 5, with
one fixed namespace constant). The Core and each device therefore arrive at the
same identity on their own.

**Country** is derived from the callsign by the existing `cty.dat` support, and
an operator's correction overrides it. A QRZ or ADIF country is used when the
file cannot place the callsign.

### 4.2 Changes and undo

All writes go through one operation, `LogbookStore::apply(ChangeSet)`. A change
set carries an `op_id`, the revision each contact was based on, and only the
fields that changed. It is one transaction: the contact, its history and its
service queue entries commit together or not at all. Applying the same `op_id`
twice has no second effect.

Undo writes a new change that reverses a whole group. It is refused, naming the
contact, when a later change touched any contact in the group. Undo itself can
be undone.

Undoing what a match with Wavelog, or a later look, brought in changes nothing
in Wavelog. The contacts leave this log only and are remembered as left out, so
neither a reading nor a correction in Wavelog brings them back. A new first look
lists them again. Blanks that were filled from Wavelog are blank again here and
count as settled differences. Undoing a single correction that came from Wavelog
does send our value back.

Deleting sets `deleted_at`. The contact leaves every count, award and map,
stays under the Deleted filter, and can be restored. It is never purged
automatically.

### 4.3 Upgrade from schema 1

1. Check the free disk space and the integrity of the old database.
2. Copy the old file beside it with a dated name, using SQLite's backup
   operation. Never overwrite an earlier copy.
3. Upgrade in one transaction. Compare the contact count and the set of ADIF
   records before committing.
4. On any mismatch, roll back. If the old log is whole, leave it in use, read
   and add only, with the reason shown. If it is damaged, or is not whole after
   the attempt, follow section 10: leave the file untouched, read and export
   what can still be read, refuse every write with the reason, and keep the
   contact in the form. Name the copy when one was made.

Unsent contacts keep their place in the sending queue. Schema 1 does not record
which other contacts were sent or imported, so none of them is queued. The
first look at both logs (section 6.5) settles them. An older build cannot open schema 2, so going back means
restoring the dated copy and importing contacts logged since then. The release
notes say so.

### 4.4 Backups

The Core backs up nightly, before any import, before a restore, and before any
one action that changes 20 or more contacts. It keeps 14 nightly and 8 weekly
copies, and the last 10 made before a change. The desktop can keep a second
copy on that computer.

**Look…** shows what a restore would bring back, move to Deleted, and change
before anything happens. Restoring is an ordinary change group, so it can be
undone and it reaches Wavelog. When free space is short, the Core stops making
new backups and says so. It never removes the only good copy.

### 4.5 A desktop with no separate Core

A desktop running its own radio plays the Core's part. The same store and
services run inside it, "Runs on the Core" reads "Runs on this computer", and
work resumes when the application next opens. The services take a store, a
credential store and a clock as inputs. They do not depend on the headless
program.

## 5. Keeping devices in step

### 5.1 Messages

The paired session gains `logbook.exchange.v2`, offered only when both ends
advertise `logbookVersion` 2. The Core's side is a new entry in
`StationCapabilities`, following the existing rule for added features. As today, only a paired,
authenticated device in a complete session may use it.

| Request | Purpose |
|---|---|
| `exchange` | Send outbox changes, receive changes after a sequence number |
| `snapshot` | Copy the whole log in pages for a new or repaired device |
| `lookup` | Ask the Core for a QRZ record |
| `answer` | Answer a question |
| `service` | Read a service's state, turn it on or off, test it, or replace its sign-in |
| `backup` | List, make, preview or restore a backup |
| `spot` | Send a spot through the Core |

Messages keep the current size limits (64 contacts, 192 KiB per batch, 256 KiB
per request). A changed Core log identity or a gap in the sequence causes a
fresh snapshot. The outbox is kept and sent again after it.

### 5.2 Offline changes from two devices

| Situation | Result |
|---|---|
| Two devices changed different details | Both are kept. |
| Two devices changed the same detail | The change that reaches the Core last stands. Both values are in the history, and Undo works. |
| One device deleted, another edited without knowing | The contact is kept with the edit. The history says why. |
| The same station was logged on two devices, at least one of them offline, same band and mode group, within 10 minutes | A question: "Is this the same contact?" |

"Yes, keep one" keeps the copy that raised the question, fills its blanks from
the other, and moves the other to Deleted. "No, keep both" is remembered.
Either answer can be undone.

### 5.3 Older versions

An older device can still add contacts to an upgraded Core, and receives new
ones. It does not see corrections or deletions. An upgraded device connected to
an older Core keeps today's add-only copying. It holds corrections in its
outbox and shows "This Core needs an update to receive corrections."

### 5.4 Questions

There are four kinds: the same contact on two devices, the same detail changed
here and in Wavelog, a contact deleted in Wavelog, and many contacts corrected
in Wavelog at once. They live on the Core,
so any device can answer and the answer clears it everywhere. An answer needs a
connection to the Core. A Wavelog question also needs Wavelog to be reachable
and its key to be sufficient. When it cannot be answered, its buttons are
disabled with the reason beside them.

One offer is not a question on the Core, because only one device can answer it.
When the Core has another log than before, as after a backup took its place, a
device can hold contacts that the new log lacks. That device says how many, in
the problem strip and in Backups. **Add to the log** adds them as one change with
one **Undo**. It shows how far it is, can be stopped, and goes on when the window
is closed. **Leave out** can be undone too. A contact is not offered when it is
in Deleted, or when the same callsign, time, band and mode is in the new log.

## 6. Wavelog, both ways

### 6.1 What Wavelog offers

Read from the Wavelog 3.2.6 source, `application/libraries/api_v2/`:

* `GET /api/v2/qso` accepts `since_id` and up to 5,000 contacts a page, and
  returns the total.
* There is no "changed since" request, no list of deleted contacts and no time
  of last change. Corrections and deletions can only be found by reading the
  log and comparing it with the last reading.
* `POST` adds. It refuses a contact matching an existing one by station
  location, callsign, band and mode in the same minute. Version 1 does the
  same.
* `PATCH` changes only the fields sent. `DELETE` removes one contact.
* `PATCH` cannot change LoTW or eQSL status, contest name or operator, and does
  not recalculate the country. `GET` does not return the country or LoTW and
  eQSL status.
* `GET /api/v2/token` reports the key's permissions without revealing the key.
* Corrections and deletions need Wavelog 3.1.0 or newer.

The key needs five permissions: read contacts, create and update contacts,
delete contacts, read station locations, and create and update radios. Setup
lists them in Wavelog's own words, because no preset there covers all five.

### 6.2 Timing

| Work | When |
|---|---|
| Send a new contact, correction or deletion | At once, then retry with increasing waits |
| Look for new contacts | Every 5 minutes |
| Read and compare the whole log | Every hour, and on **Check now** |
| Send frequency and mode | When they change, at most twice a second |

A reading counts only when every page arrived, the total stayed the same
throughout, and the number of distinct contacts equals that total. Otherwise it
is discarded and tried again. **A contact is never treated as deleted from a
partial reading.** Wavelog's `Retry-After` is honored.

### 6.3 Comparing

Each linked contact has three versions: the Core's, Wavelog's now, and the
values Wavelog last reported. For each field:

| Core changed | Wavelog changed | Result |
|---|---|---|
| No | Yes | Take Wavelog's value. When one reading would change 20 or more contacts here, ask once first. |
| Yes | No | Send ours. |
| Yes, to the same value | Yes | Nothing to do. |
| Yes, to a different value | Yes | Ask, line by line. |

Values are normalized first: capital letters, frequency in hertz, time to the
minute when one side has no seconds, and grid letters. A change that came from
Wavelog is never sent back.

For two contacts that were never linked before, a start or an end less than one
minute apart is no difference, and neither is a submode only one side has. Each
keeps its own. A frequency that Wavelog made up from the band is not taken.

Wavelog takes the start and the end of a contact together or not at all. While
the operator is asked about one of them, neither is sent. A card status is sent
with its date, because Wavelog would put today's date there.

Before a correction or deletion is sent, the Core reads that one contact again,
so a change made in Wavelog minutes earlier is not overwritten. If we deleted a
contact that Wavelog has since corrected, the contact comes back with the
correction and the history says why.

A deletion in Wavelog raises the question "Keep, and put back in Wavelog" or
"Delete here too". When 20 or more are missing at once they are grouped into
one question that says to check Wavelog first.

A contact that was entered or imported in Wavelog again has a new number. When a
whole reading shows that the old number is gone, or stands for another contact,
and exactly one of ours fits, the link moves to the new number. Nothing is added
or asked. Anything less certain is counted as unsure and left alone.

When 20 or more linked contacts have another callsign or start time in one
reading, nothing is changed and nothing is sent. One question says that Wavelog
may have been replaced or filled again, and its answer leads back to the first
look (6.5).

Any reading or answer that would change 20 or more contacts makes a backup
first. Without one it changes nothing and says so. A contact the log cannot
take is named with the reason.

### 6.4 Adding

An added contact is matched with Wavelog before it is counted as sent, so a
lost reply cannot create a second copy. If Wavelog refuses it as a duplicate,
the Core finds that contact by station, band, mode and time and links the two.
If that Wavelog contact is already linked to another of ours, ours is listed as
"Wavelog already has this station in the same minute and will not take another."
It does not hold up later contacts.

### 6.5 First connection

Nothing changes until the operator has seen **First look at both logs**: how
many are the same, only in Wavelog, only here, and different. Two checkboxes
choose what to bring in and what to send. **Match the logs** backs up first,
then does it. Contacts that differ become questions.

Contacts match on callsign, band and mode group, within 2 minutes. Exactly one
candidate on each side is a match. Anything less certain is shown and not
guessed. A new server or a key belonging to another account is a new
destination and starts here again.

### 6.6 Station locations

Setup maps each NereusSDR location to a Wavelog location, or to **Do not
send**. The map is used in reverse for contacts coming in. An unknown Wavelog
location is added here. NereusSDR never creates, changes or deletes a location
in Wavelog, because deleting one there deletes its contacts.

### 6.7 What stays on the Core

Contest name, operator, NereusSDR's country correction and other fields the
Wavelog interface cannot change remain in the NereusSDR log. When a callsign
correction changes the country, the history line says Wavelog still shows the
old one.

### 6.8 The key in use today

The older add-only key keeps working as now, through the version 1 interface:
new contacts and radio frequency continue. Setup says "This key can only add
contacts" and leads to making a new one. The table of locations and **Do not
send** hold for it too, and Setup shows the table. When Wavelog does not list its
locations for that key, Setup shows the ones known from before and says that a
newer key lists them all. Switching keeps the waiting contacts and runs the
first look. A key that can do less than the saved one is kept only after a yes.

## 7. Other services

| Service | Runs on | Sends | Brings back |
|---|---|---|---|
| QRZ lookups | Core | | Name, address, grid, photo, license, QSL details |
| QRZ logbook | Core | New contacts | Confirmations nightly, missing contacts when asked |
| eQSL | Core | New contacts, once turned on | Confirmations nightly |
| LoTW | The computer with TQSL | Signed contacts daily | Confirmations nightly |
| WSJT-X | The computer running it, or another computer on the network | | Finished contacts |
| DX cluster | Core | Spots | Spots |
| POTA | Core | Opens the POTA page (section 16) | Spots, park names |
| SOTAwatch | Core | Opens the SOTAwatch page (section 16) | Spots, once SOTA permits it; summit names from the operator's file |

**QRZ lookups.** `QrzClient` moves from the interface library to the core
library with its behavior and copyright intact. The Core caches found records
for the session. Photos are fetched by the Core, limited in size and type, and
cached. The existing QRZ sign-in on a desktop is offered once to the Core and
never copied silently. With no answer from QRZ, the log still fills in stations
worked before.

**QRZ logbook.** This uses the separate QRZ logbook key and
`https://logbook.qrz.com/api`. A duplicate refusal counts as already sent.
**Compare** shows contacts only on QRZ, confirmations and differences before
anything changes. Corrections and deletions are not sent to QRZ, and Setup says
so.

**eQSL.** Requests use HTTPS form posts, never a password in an address. Each
contact carries the eQSL location nickname from the location map. The reply is
read record by record. A duplicate counts as sent. Turning it on asks whether
to start from today or send older contacts, with the count. For eQSL and for the
QRZ logbook, a different account counts as new and is asked again.

**LoTW.** TQSL signs on the computer that holds the certificate. Contacts wait
on the Core until that computer is available. NereusSDR runs TQSL unattended
with its duplicate-safe option and reads its final status code. Setup maps each
NereusSDR location to a TQSL station location, or to **Do not send**. A contact is
marked sent only on success. Contacts that TQSL left out are marked as left out,
shown with their count, and not tried again until the operator asks.
Confirmations are requested from the last date
LoTW reported, and that date is saved only after the whole file is applied.

**Confirmations.** LoTW and paper cards count toward DXCC, States and Zones.
QRZ and eQSL confirmations are shown and do not count there.

**WSJT-X.** NereusSDR reads the program's logged-contact message. A finished
contact is logged by itself when that option is on. If the same station, band
and mode was logged within 10 minutes, or the option is off, the contact is held
under **Waiting for you** with Log it and Skip. It never touches the contact
being typed. Held contacts survive a restart. The packet reader rejects
truncated, oversized and wrong-version messages.

**Spots.** Sending a spot always takes a deliberate press and shows the exact
line first. The frequency must be inside an amateur band and the comment is
limited to 30 characters. Results are reported per destination, so a POTA
success is not hidden by a cluster failure.

## 8. Desktop

### 8.1 The window

The header shows frequency, band, mode, transmit slice, UTC, the status trail
(this computer, Core, Wavelog, QRZ), the location in use, confirmed totals for
DXCC, States and Zones, and the contact count. A strip under it appears when a
service is broken, with **Fix…** and **Later**.

Layouts are Operate, Map, Digital, DX chase, Contest, Parks and summits,
Review, Awards, Stats and Sync. Panels can be dragged, resized, made to fill
the window, closed, reopened from a Panels menu, and sent to the main window
and back. **Reset this layout** restores one layout only. The arrangement is
saved per computer. Every panel has a usable minimum size, and no divider may
trap a panel at a width that cannot be changed.

A blank value shows blank or a dash. The words "null", "undefined" and "NaN"
never appear.

### 8.2 Logging

* Typing a callsign fills details from the log first, then QRZ, marked LOG or
  QRZ. A value the operator typed is never replaced.
* Reports start at 59 for phone, 599 for CW and -10 for FT8 and FT4.
* Lamps: New country, New band, New mode, Dupe, Need QSL, Alert, LoTW, QRZ.
* Dupe means the same station, band and mode group in the last 24 hours, or
  within the current contest.
* Enter logs, Esc clears. **Turn beam** shows the heading and uses the existing
  rotor control.
* The frequency and mode are those of the slice chosen for transmit at the
  moment of logging.

### 8.3 Panels

| Panel | What it does |
|---|---|
| New contact | Entry form, lamps, Log contact, Next needed, Spot…, Turn beam |
| Station and QRZ | Photo, name, place, "Your first … contact", one-press fill of blank details, small beam map, bands and modes worked and confirmed, earlier contacts |
| Log | Sortable table with chosen columns, filters, date bar, saved views, multi-select, one or many edits, Deleted and Restore |
| Map | World or beam headings, paths, grid squares, day and night, live spots, color by band or confirmation, replay |
| On the air, Band map | Spots ranked new country, new on band, new for mode, not confirmed; click tunes and fills the form |
| Awards | DXCC, States, CQ zones, continents, grids, WPX, IOTA, US counties, parks, summits; worked and confirmed, by band and mode, and only what is needed |
| Statistics | Hours, bands, calendar, years, modes, countries, distance; every figure opens its contacts |
| Contest | CQ World Wide and ARRL Field Day, exchange, serial, dupes, score, rate, Cabrillo export |
| Parks and summits | Progress to 10 contacts or 4 stations, exports, hunted counts, spots, spot myself, park to park and summit to summit |
| Confirmations | Who to ask, Ask all, and a card picture in three designs |
| Check log | Problems with Fix, Fix all, Open and It's fine |
| Sync and history | Service state, waiting changes, questions, and undo for any change |
| Alerts, WSJT-X, Station locations, Backups, Your QRZ logbook | As described in sections 4 and 7 |

Check log looks for a band that does not fit the frequency, the operator's own
callsign, a wrong country, a grid far from the country, an invalid state or
mode, possible duplicates within 10 minutes, no frequency, and no grid.
**It's fine** is remembered for that contact and rule until the contact
changes.

Editing many contacts saves only the fields the operator changed. Validation
covers callsign, time, amateur band, agreement of band and frequency, and grid.

In the main window, callsign labels on the panadapter take the color of what is
needed, and clicking one tunes and fills the form. These draw through the
existing spot overlay.

### 8.4 Files

Import ADIF, with the duplicates shown before anything is added. Export ADIF
(all, shown or selected), CSV and Cabrillo, POTA ADIF, and SOTA CSV.

### 8.5 Setup

A **Logbook** section replaces the Wavelog page: Overview with **Test
everything**, Wavelog, QRZ, LoTW, eQSL, WSJT-X and Spots. Each page shows a
status line, its fields, **Test and save**, **Disconnect**, and where it runs.
A saved password or key is never shown again. A failed test leaves the previous
working sign-in in use. Testing never adds a contact anywhere.

## 9. iPhone and iPad

Both use the same log copy, outbox and Core requests as the desktop. The copy
is a SQLite file through the system library, protected until the first unlock
after a restart, so a contact can be saved while the screen is locked. It adds
no third-party package.

### 9.1 Shared behavior

* **Tools > Logbook** has Contacts, Activate, Awards and Map.
* One box searches the log and looks up any callsign on QRZ, worked or not.
* A station page shows everything QRZ knows, the beam heading and earlier
  contacts. One button fills blank details of a logged contact.
* Edit, delete, undo and the list of changes work as on the desktop.
* With no signal, logging, editing, awards and the map still work. QRZ details
  follow when the connection returns. Spots, beam control and answers to
  questions are disabled with the reason.
* **Another radio** lets a contact be logged with a band, frequency and mode
  chosen by hand.
* Activations count toward 10 contacts or 4 different stations, and finish with
  the share sheet.
* Location is used only when the operator turns on logging from here or nearby
  parks and summits. It stays on the device except for the grid saved in a
  contact.

### 9.2 iPhone

| Screen | LOG button |
|---|---|
| Upright | Beside PTT and VOICE, just past VOICE |
| Upright with the thumbwheel | In the row above the thumbwheel |
| Sideways | A row in the +RX, BAND and ANT button block |

It may not overlap tuning, PTT, VOICE or the transmit meters in any
combination of those settings. The entry sheet keeps PTT in reach and stays
open for the next contact unless that is turned off. PTT there is the existing
control with its existing rules. The logbook adds no way to transmit.

### 9.3 iPad

* On its side: a Log panel in the right column, with LOG under ATT. With the
  column hidden, a card opens over the band.
* Upright: the Log panel sits under the S-meter, and logging opens a card above
  the keyboard.
* The Logbook page puts the list and the station side by side, with sorting,
  arrow keys, multi-select and sharing. Awards are drawn large. A map dot opens
  its contact beside the map.
* An external keyboard works throughout.

### 9.4 Logbook settings

Reached from the gear in the Logbook and from Setup. Each group is marked
**This phone** (or iPad) or **Core**.

* This device: show the LOG button, show the Log panel (iPad), stay open after
  logging, log from here, suggest nearby parks and summits, copy the log from
  the Core again.
* Core, for every device: QRZ sign-in, and Wavelog, QRZ logbook and eQSL on or
  off. The rest of their setup is on a computer.

**Copy the log again** replaces the copy only after the new one is complete,
and keeps unsent changes.

### 9.5 Wavelog questions

New contacts from Wavelog arrive silently. A question shows as an amber dot on
Tools, "1 question" on the Logbook row, a line at the top of the Logbook and
**Needs you** on the contact. It opens only when tapped.

## 10. When something goes wrong

| Problem | What the operator sees | What happens to contacts |
|---|---|---|
| Wavelog refuses the key | Make a new key, with the steps | Wait on the Core |
| Wavelog does not answer | It keeps trying; check the address | Wait on the Core |
| The key can only add, or lacks a permission | Names what is missing | New contacts still go if allowed |
| Wavelog is older than 3.1.0 | Update Wavelog for corrections | New contacts still go |
| QRZ password refused | Sign in again | Logging continues; the log still fills in known stations |
| QRZ subscription ended | Says which details stop | Logging continues |
| LoTW certificate expired | Renew it in TQSL | Wait on the Core |
| TQSL is missing | Where to get it, or choose its location | Wait on the Core |
| eQSL password refused | Enter it again | Wait on the Core |
| WSJT-X is silent | What to check in WSJT-X | Nothing lost; WSJT-X keeps its own log |
| DX cluster does not answer | Check the address or try another | Logging unaffected |
| The Core is unreachable | "No signal" or "Core offline" | Wait on the device |
| Storage is full or damaged | The contact is not reported as logged, and the form keeps it | Existing log is left untouched; restore is offered |

Every service message ends with how many are waiting and "Nothing is lost." only
when that is true. One refused contact does not hold up those behind it. A
refused sign-in pauses that service only. **Later** quiets the strip for the
day; the status dot stays.

## 11. Safety and privacy

* The logbook never starts a transmission and never enables MOX, TUNE, PTT,
  two-tone or calibration. No DSP or transmit code changes.
* Clicking a spot tunes the slice through the existing permission checks. It
  can move the beam only by the operator's press.
* Log and network work never runs on the audio or connection threads. The store
  has its own worker, and long tasks yield between batches.
* On the Core, service sign-ins live in the encrypted service store already used
  for Wavelog. On a desktop they live in the system's credential store. None go
  into settings files, logs, support bundles, backups or replies to a device,
  with one exception: a QRZ sign-in that an older desktop saved in its settings
  file stays there until the operator moves it, or where there is no safe store.
* Every connection uses HTTPS except to the same computer. Redirects are
  refused, so a key cannot be sent elsewhere. The DX cluster and WSJT-X are the
  exceptions: they have no encryption and carry no password.
* Text from QRZ, Wavelog and spots is shown as plain text. Links open only after
  a press, and only to web addresses.
* Support bundles contain counts and error kinds, not contacts.
* Automated tests use temporary logs and local stand-in servers. They never use
  a real account or an operator's log.

## 12. Limits and speed

Measured with a generated log of 100,000 contacts on the desktop, a Raspberry
Pi 5 Core, and the oldest supported iPhone:

| Action | Target |
|---|---|
| A key press in the entry form | Under 50 ms |
| Filter or search the log | Under 200 ms desktop, 300 ms phone |
| Save a contact on the device | Under 100 ms |
| A contact appears on another connected device | Under 5 seconds |
| Open the logbook window | Under 1 second |
| Receive audio while importing or comparing | No added dropouts |

Contacts, awards and statistics are read in pages or as totals. No screen loads
the whole log to draw itself.

## 13. Acceptance

**Software** means automated tests on a computer. **Integration** means
separate programs or a stand-in server. **Hardware** means a person with the
real device.

| # | Must be true | Evidence |
|---|---|---|
| 1 | A schema 1 log upgrades with every contact and unknown field intact, and a forced failure at each step leaves the old log usable | Software |
| 2 | Add, edit, delete, restore, group edits and undo behave as in section 4, including the refusal when a newer change exists | Software |
| 3 | The Core and an upgraded device compute the same identity for every carried-over contact | Software |
| 4 | Two devices working offline reach the same log for every row of section 5.2, with lost replies and repeated messages | Integration |
| 5 | Old device with new Core and new device with old Core lose nothing | Integration |
| 6 | An unpaired or incomplete session cannot read, change or configure anything, and no reply contains a sign-in | Integration |
| 7 | Every row of section 6.3 gives the stated result; partial pages never produce a deletion; a lost reply never doubles a contact | Integration, stand-in Wavelog |
| 8 | The same exchange works against an unmodified Wavelog 3.2.6 with invented contacts in a private test installation | Integration |
| 9 | QRZ, eQSL, LoTW, spots and WSJT-X each pass success, refusal, no answer and damaged reply | Integration, stand-in services |
| 10 | Every problem in section 10 shows its words, its fix and a true waiting count | Software and rendered screens |
| 11 | A backup made on one Core restores on another, and the restore can be undone | Integration |
| 12 | Awards and statistics match hand-checked results on a fixed invented log | Software |
| 13 | ADIF export and import returns the same contacts; Cabrillo, POTA and SOTA files match their published formats | Software |
| 14 | Every approved desktop, iPhone and iPad screen is rendered at real sizes and looked at beside its mockup | Rendered screens |
| 15 | LOG never overlaps another control in any tuning, VOICE, transmit and rotation setting | Software and rendered screens |
| 16 | Nothing from Wavelog opens over the phone or iPad radio screen | Software |
| 17 | The targets in section 12 are met | Software, and Hardware for the Pi and phone |
| 18 | Logging, lookup and sending work from a phone with every computer closed | Hardware |
| 19 | A phone logs with no signal, is restarted, reconnects, and its contacts reach the Core once | Hardware |
| 20 | JJ approves the first connection between his own log and Wavelog after seeing the first look | Hardware, by JJ |

Tests for changed code run while building. The full set runs once when the pull
request is ready.

## 14. Build order

One plan, in this order. Each step leaves a working logbook.

1. Commit the current Wavelog work. Schema 2, upgrade, changes, undo, backups.
2. Device exchange version 2, questions, older-version behavior.
3. QRZ on the Core, credentials, service queues.
4. Desktop window, shared entry, Log, Station, Map, main-window panels.
5. Wavelog both ways, Sync, Setup.
6. On the air, Band map, alerts, sending spots, WSJT-X.
7. Awards, Statistics, Check log, Confirmations, QRZ logbook, eQSL, LoTW.
8. Contest, Parks and summits, exports.
9. iPhone, then iPad.
10. Acceptance on real hardware.

A port from Longpath, QLog, Wavelog or CQRLOG follows
`docs/attribution/HOW-TO-PORT.md`: source header and inline comments intact,
modification history, cite, and provenance row in the same commit. Longpath
rows go in `docs/attribution/LONGPATH-PROVENANCE.md`. Any other upstream gets a
license check first. Studying behavior needs no port header.

## 15. Points JJ confirmed

All confirmed December 22, 2026.

**One difference from an approved screen.** The Setup mockup marks the DX
cluster and SOTAwatch **Runs on this Mac**. The Core already runs the DX cluster
for a remote window, and a phone needs both to send a spot with the Mac off.
This spec puts both on the Core and changes the label.

Smaller calls made while writing:

| Call | Chosen |
|---|---|
| Two of our own devices change the same detail offline | The one reaching the Core last stands, with undo |
| Deleted on one side, corrected on the other | Keep the contact |
| Deleted contacts | Kept until the operator restores them; no automatic purge |
| Backups kept | 14 nightly, 8 weekly, 10 made before a change |
| Size of a change that makes a backup first | 20 contacts |
| Same contact on two devices, or from WSJT-X | Within 10 minutes |
| Matching during the first look | Within 2 minutes |
| Corrections and deletions after sending to QRZ, eQSL or LoTW | Stay in NereusSDR and Wavelog; the contact says it was already sent |

## 16. Facts to confirm while building

These were not established from an official source while writing. Planning on
December 22, 2026 settled some of them; the rest must be read or observed
before the code that depends on them is written:

* **QRZ logbook.** The official page refuses automated reading. The address,
  the add and fetch actions, the changed-since option and the duplicate wording
  are known from working code in Wavelog and QLog. Paging, contact numbers and
  usage rules need the page itself.
* **SOTA.** Settled for spots. SOTA's published
  [terms](https://api-db2.sota.org.uk/) allow new programs to read only, say
  requests to post spots will be denied, and do not allow AI-written programs.
  NereusSDR therefore does not connect to it without SOTA's permission in
  writing. The spot button opens the SOTAwatch page with the details ready to
  copy. Summit spots that arrive through the DX cluster still show. The CSV
  version 2 column rules remain to be read.
* **POTA.** Settled. No supported public interface for sending a spot was found
  in POTA's documentation. The button opens the POTA page with the details ready
  to copy.
* **WSJT-X.** Settled from the WSJT-X source, `Network/NetworkMessage.hpp`:
  message 5 is a logged contact and message 12 is the same contact as ADIF.
* **TQSL.** The part of its source that was read exits with the code it prints.
  Both are checked, and a disagreement counts as a failure.
* **LoTW and eQSL.** Neither page states a request limit. Use one request at a
  time and the daily schedule.

Official pages used: eQSL
[upload](https://www.eqsl.cc/qslcard/ImportADIF.txt) and
[inbox](https://www.eqsl.cc/qslcard/DownloadInBox.txt), LoTW
[queries](https://lotw.arrl.org/lotw-help/developer-query-qsos-qsls/) and
[TQSL commands](https://lotw.arrl.org/lotw-help/cmdline/), and the
[POTA ADIF reference](https://docs.pota.app/docs/activator_reference/ADIF_for_POTA_reference.html).

## 17. Out of scope

* Contest types beyond the two named.
* Bureau label printing and mailing cards.
* Satellite tracking. Satellite fields in existing contacts are preserved.
* Club logs with several operators and separate permissions.
* Creating or changing Wavelog station locations.
* An Android or web logbook.
* Any change to receive, transmit, calibration or PureSignal processing.

## 18. Mockups

The design was settled on interactive mockups approved between December 21 and
22, 2026: desktop logbook and main-window panels, Setup, the twelve service
problems, Wavelog both ways, iPhone and iPad. They contain a real operator's
log, so they stay out of the repository. Acceptance row 14 compares against
them privately, using an invented log for anything committed.

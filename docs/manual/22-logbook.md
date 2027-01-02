# Station logbook

The logbook keeps your contacts, fills them in as you operate, and can keep
them in step with Wavelog, QRZ, eQSL and LoTW. Your log works without any of
those, so add only what you use.

The logbook is new in 2026.12.3. It has been
checked with invented contacts. The exchange with Wavelog was tried on a
throwaway Wavelog 3.2.6. LoTW, QRZ, eQSL, POTA, SOTAwatch, a DX cluster,
WSJT-X and a real radio have not been tried yet.

The pictures use an invented log.

Country flags show beside country names on the desktop, iPhone and iPad. A few
countries have none, and a flag is left out where it would crowd the name. The
band map and the alert strip have none.

One thing in the logbook keys your radio: the **PTT** button on the iPhone's
logging sheet, on the iPad's logging card, and on the iPad's **Log** panel while
the on-screen keyboard is up. Logging, tuning to a spot, sending a spot, WSJT-X
and **Turn beam** do not. The desktop logbook has no transmit button.

- [Before you upgrade](#before-you-upgrade)
- [Open the logbook](#open-the-logbook)
- [Log a contact](#log-a-contact)
- [Correct, delete and undo](#correct-delete-and-undo)
- [Import and export](#import-and-export)
- [Backups and restoring](#backups-and-restoring)
- [Set up the services](#set-up-the-services)
- [Questions from Wavelog](#questions-from-wavelog)
- [Look at your log](#look-at-your-log)
- [Chase spots and send one](#chase-spots-and-send-one)
- [Contests](#contests)
- [Parks and summits](#parks-and-summits)
- [iPhone and iPad](#iphone-and-ipad)
- [Limits](#limits)

## Before you upgrade

This matters only if you already have a log from an earlier test build of the
logbook. NereusSDR 2026.12.2 and earlier releases have no logbook.

The new version upgrades your log the first time it opens it. An older version
cannot open the upgraded log.

Before it changes anything, it saves a dated copy of your old log. The copy is
in the same folder as the log, and is named like
`station-logbook-before-upgrade-20261220-143000.sqlite`. The date and time in
the name are UTC. The log itself is `station-logbook.sqlite`, in the folder
that holds `NereusSDR.settings`, on the computer that runs the Core.

A second computer that uses the Core keeps its own copy of the log, in a
folder named `logbook-replicas`. Its dated copy is beside it there.

To go back to the older version:

1. In the new version, choose **Export** and then **ADIF, all contacts**. This
   keeps the contacts you logged after the upgrade.
2. Quit NereusSDR, and stop the Core.
3. In the log's folder, move `station-logbook.sqlite` somewhere safe. If there
   are files with the same name ending in `-wal` or `-shm`, move them too.
4. Copy the dated copy, and name the new copy `station-logbook.sqlite`.
5. Start the older version and import the file from step 1. Then look for
   contacts listed twice, most likely ones you corrected after the upgrade.

## Open the logbook

On the desktop, choose **Tools > Logbook...**. The **Logbook** button on the
**QSO Log** panel opens it too. **Help > Logbook Guide** opens this chapter in
your browser.

The logbook window is its own window. The buttons along the top are ready-made
layouts: **Operate**, **Map**, **Digital**, **DX chase**, **Contest**,
**Parks and summits**, **Review**, **Awards**, **Stats** and **Sync**.

[![The logbook window in the Operate layout, with New contact, Callsign and QRZ, Map, Log, On the air and Band map](images/logbook-operate.png)](images/logbook-operate.png)

- **Panels** adds a panel. **Reset this layout** puts the layout back.
- Drag a panel by its title, or drag the dividers. Each panel's menu has
  **Move left of**, **Make wider** and the like, so you never have to drag.
- A panel's menu can **Show in the main window**. **Put back** returns it.
- The top strip shows your transmit frequency, **Logging from**, and your DXCC,
  States and Zones counts. The dots show whether this computer, the Core,
  Wavelog and QRZ are working.
- When something is wrong, a strip appears with **Fix...** and **Later**.
  **Later** puts it away until midnight.

### Add the places you log from

Open **Panels**, choose **Your station locations**, then **Add a location...**.
Give it a name, callsign, grid square, watts and antenna. Then pick it under
**Logging from**.

Add a location before you use eQSL or LoTW. Contacts that name no location are
not sent to either one.

## Log a contact

1. Type the callsign in **New contact** or in the **QSO Log** panel.
2. Check **Sent** and **Rcvd**. Add a grid, name or comment if you like.
3. Press **Enter**, or click **Log contact** (**Log QSO** on the QSO Log
   panel).

While the **QSO Log** applet is showing, you type the callsign there, and the
[QRZ panel](16-spots-reporters.md#look-up-a-callsign-on-qrz) is only that
station's card, with no callsign box of its own.

Frequency, band, mode and UTC time come from your transmit slice, XIT included.
In a split, the frequency you listen on is saved too, when it is on the same
band. A slice on another band is not saved.

The mode box in the form shows the mode the contact is logged with. RADE is
logged as **Digital voice (FreeDV)**. To log another mode, choose it there. That
choice is for this contact only: the box follows the radio again once the
contact is logged, when you clear the form, or when the radio changes mode. In
DIGU and DIGL you have to choose the mode, such as FT8, because the radio does
not know which one it is. That choice stays for the next contact.

NORA V2, PACE V1 and MONDRIAN are logged as **Digital voice**, because log files
have no name of their own for them. If you leave **Comment** empty, it is filled
with **NORA V2**, **PACE V1** or **MONDRIAN 1**, and you can change or delete it
before you log the contact. It follows the radio when you change mode. A comment
you typed is never changed.

**Esc** or **Clear** empties the form without saving. If a spot replaces what
you had typed, **Go back to** that callsign brings it back.

The lamps tell you about the station: **NEW COUNTRY**, **NEW BAND**,
**NEW MODE**, **DUPE**, **NEED QSL**, **ALERT**, **LoTW** and **QRZ**. A small
**LOG** or **QRZ** tag beside a field shows where it was filled in from.
**Callsign and QRZ** shows the photo, the heading, earlier contacts, and
**Turn beam** if you have a rotor. **Fill blanks** adds what is known to an
older contact.

A second contact with the same station is allowed. **DUPE** only warns you.

While a park, summit or contest is running, a line says so in **New contact**,
on the **QSO Log** panel and beside the layout buttons, with **Finish** or
**End**.

## Correct, delete and undo

In the **Log** panel:

- Double-click a contact, or select it and click **Edit...**. Change the
  fields and click **Save**. Only the fields you change are saved. **History**
  shows what changed, when and where.
- Select several contacts to change one field on all of them. Where they
  differ, **Clear** beside the field, or **Not set** in a list, makes it blank
  in all of them. **Cancel** stops a save that is running and says how many
  were changed.
- To delete, open **More** and choose **Delete**, or press the **Delete** key.
  The contact moves to **Deleted**. Click **Undo**, or find it under the
  **Deleted** filter and **Restore** it. With 20 or more contacts selected, a
  question comes first. It says how many there are, and whether they are
  deleted from Wavelog too.

A change to many contacts shows its progress with **Stop**, then offers
**Undo**. It carries on if you close the window.

**Sync** shows **Changes to your log**, each with **Undo**. An undo is refused
if the contact was changed again later.

Corrections and deletions are not sent to QRZ, eQSL or LoTW. Fix those on
their own websites if it matters.

## Import and export

Click **Import...** and choose an ADIF file. You see a count of what is new,
what you already have, what is close to one you have, and what cannot be read.
Nothing is added until you press the **Add** button.

[![The import preview, listing new, already logged, close and unreadable contacts](images/logbook-import.png)](images/logbook-import.png)

Imported contacts go into your log only. To send them on, click **Send these to
my services** afterwards. They go to every service you have turned on, and the
line above the button names them. **Undo** takes the import back.

**Export** saves ADIF (all, shown or selected), a CSV table, or Cabrillo for
a contest.

**Review** has **Check log**. It lists contacts that look wrong. **Fix** or
**Fix all** changes only those with a certain answer. **It's fine** hides one
until that contact changes.

## Backups and restoring

The Core backs up every night at 3:00 and before any big change, such as an
import or a change to 20 or more contacts. The backups are in a folder named
`logbook-backups`.

It keeps the last 14 nightly, 8 weekly, 10 made before a change, and 10 you
asked for with **Back up now**.

To see them, open **Panels** and choose **Backups**, or use the **Sync** layout.

1. Click **Look...** beside a backup. You see what it would bring back, move to
   **Deleted**, or change. Nothing has happened yet.
2. Click **Restore**. Your log is backed up first, and you can undo it.
   Wavelog gets the same changes.

**Save as ADIF...** saves a backup as a file without restoring it.

To keep a second copy on the computer you are using, click **Folder...** under
**Keep a second copy on this computer**. Do this. A backup on the same disk as
the log does not survive a dead disk. If the Core's disk dies, copy that file
into the new Core's `logbook-backups` folder. Click **Look...** beside it there,
then **Use this backup**, or **Restore** if that Core has a log already. When the
log suddenly has far fewer contacts, the copy from before stays in the folder
too.

If the log file is missing, empty or damaged, the logbook says so and does not
make a new one by itself. Choose a backup and press **Look...**, then
**Use this backup**, or choose **Start a new, empty log**. The iPhone and iPad
say it too, at the top of the Logbook and in **Logbook settings**. Their own copy
stays, and what you log there waits until the Core has a log again.

[![The Backups panel after the log file was lost, with one backup opened and Use this backup](images/logbook-backups.png)](images/logbook-backups.png)

### Contacts only one device has

A backup can be older than your last contacts. A computer, iPhone or iPad that
keeps its own copy may then have contacts that the Core's log lacks. It says how
many. On the desktop, click **Fix...** to open **Backups**. Then click **Add to
the log** or **Leave out**. On an iPhone or iPad the same buttons are at the
top of the Logbook. **Undo** takes either back. Contacts that are in
**Deleted** are not offered.

[![An iPhone offering to add 9 contacts that are only on the phone, with Add to the log and Leave out](images/logbook-iphone-offer.png)](images/logbook-iphone-offer.png)

## Set up the services

Click **Setup...** in the logbook, or choose **File > Settings...** and open
**Logbook**. **Overview** shows each service, with **Set up** or **Open**, and
**Test everything**.

[![Logbook services, listing Wavelog, QRZ, LoTW, eQSL, WSJT-X and Spots](images/logbook-services.png)](images/logbook-services.png)

Each page says where the service runs: on the Core, or on the computer you are
using. Sign-ins are kept there and are not copied into settings files, backups
or support bundles.

On a Linux Core, the Core needs a storage key before it can keep any sign-in.
See **Shared logbook and Wavelog on a paired Core** in the
[README](https://github.com/boydsoftprez/NereusSDR/blob/main/README.md#shared-logbook-and-wavelog-on-a-paired-core). Without it the page says
**This Core has no safe place to keep a sign-in.**

When you turn on **Send new contacts** and you already have older ones, you are
asked. Choose **Only new ones from now on** or **Send them too**. On the
**Your QRZ logbook** panel the buttons are **Start from today** and **Send the
older ones too**. If a page later says that contacts from before a day were not
sent, **Send them too** beside it sends them.

If you sign in to a different QRZ logbook or eQSL account, sending turns off.
Turn it on again, and you are asked about older contacts again.

### Wavelog

Wavelog is kept in step both ways.

1. In Wavelog, open your account menu and choose **API Keys**. Under **API
   Tokens (API v2)**, make a token and tick these five: **Read QSOs**,
   **Create and update QSOs**, **Delete QSOs**, **Read station locations** and
   **Create and update radios**. Wavelog shows the key only once. This kind of
   key needs Wavelog 3.1.0 or later.
2. On the **Wavelog** page, enter your **Address** and the **Key**, and click
   **Test and save**. A missing permission is marked. The key is still saved,
   and new contacts still go if it allows that. If the saved key can do more
   than the new one, the saved one stays in use until you click **Use the new
   key anyway**.
3. Choose the **Wavelog location** for contacts that name none.
4. Under **Locations**, say where each of your places goes, or choose
   **Do not send**.
5. Under **First look at both logs**, click **Look at both logs**. This only
   counts. It changes nothing.
6. Read the counts. Leave **Bring in...** and **Send...** ticked, or clear
   them, and click **Match the logs**. Your log is backed up first. What
   differs becomes a question for you.
7. Scroll up and turn on **Send and receive contacts by itself**.

[![The Wavelog page with the key, the five permissions, locations and the first look](images/logbook-wavelog.png)](images/logbook-wavelog.png)

New contacts, corrections and deletions then go within seconds. New contacts
made in Wavelog arrive within 5 minutes, and corrections within the hour.
**Check now** looks at once. Something deleted in Wavelog is never deleted
here until you say so. If 20 or more contacts here would change at once,
nothing changes until you answer a question about it.

**Your radio in Wavelog** sends the frequency and mode for Wavelog's logging
page. It runs on the computer you are using. If it says the key stays on the
Core, press **Replace...** and enter the address and key again.

Wavelog's older kind of key can only add contacts. Corrections and deletions
stay here, and nothing comes back. **Locations** and **Do not send** still
hold. If Wavelog does not list its locations for that key, only the ones known
from before are there. A newer key lists them all.

Wavelog cannot hold everything. A value too long for Wavelog is shortened
there, and your log keeps the whole value. A correction to the times of some
contacts that end the next day is not sent. The contact is listed with
**Correct the times in Wavelog**.

### QRZ

There are two parts.

**Lookups** fill in names, places and photos. Enter your QRZ **Username** and
**Password** and click **Test and save**. The full record needs a QRZ
subscription.

**Your QRZ logbook** needs its own **Logbook key**, from your logbook's
Settings page on QRZ.com. It is not your password, and it needs a QRZ
subscription.

1. Enter the key and click **Test and save**. If it belongs to another
   callsign, nothing is sent or read until you click
   **Yes, use this logbook**.
2. Turn on **Send new contacts** and, if you like,
   **Bring back confirmations every night**.

Only new contacts are sent. Corrections and deletions are not sent to QRZ. QRZ
confirmations do not count for DXCC.

**Compare the two logs...** opens **Your QRZ logbook**. It shows what is only
there, what is only here, and what differs. Nothing is added until you click
**Bring in**, and one **Undo** takes it back.

### LoTW

Only ARRL's TQSL program can sign contacts for LoTW. Install it on the
computer you are using.

1. On the **LoTW** page, check that TQSL was found. Use **Get TQSL from
   ARRL**, **Choose...** or **Look again** if not.
2. Under **TQSL locations**, pick the TQSL station location for each of your
   places, or **Do not send**.
3. Turn on **Send new contacts**. They go once a day.
4. Under **Confirmations**, enter your LoTW website **Username** and
   **Password**. These are only used to collect confirmations.

Contacts are sent only while NereusSDR is open on a computer with TQSL. Until
then they wait. Corrections and deletions are not sent to LoTW. A contact you
correct after it was sent is not sent again.

TQSL can leave contacts out, because LoTW has them already or because they are
outside the dates of your certificate. The page says how many and why. They are
not tried again by themselves. Once the cause is fixed, click **Send them
again**.

### eQSL

1. On the **eQSL** page, under **Account**, enter your **Username** (your
   callsign at eQSL) and **Password**, and click **Test and save**.
2. Under **QTH nicknames**, type the nickname for each of your places, as it is
   in your eQSL profile. Leave one empty to send nothing from there.
3. Turn on **Send new contacts**.

Cards are collected every night. **Check for cards** collects them now.

Corrections and deletions are not sent to eQSL. A contact you correct after it
was sent is not sent again. Your comments are not sent.

### WSJT-X

1. On the **WSJT-X** page, turn on **Listen for WSJT-X**.
2. Choose whether WSJT-X runs on this computer or **Another computer**.
3. In WSJT-X, open **Settings**, then **Reporting**. Set **UDP Server** and
   **UDP Server port number** to what the page shows. **Copy** helps.
4. Turn on **Log them by themselves** if you want finished contacts saved
   without asking. It starts off.

A contact that waits for you shows **Log it** and **Skip** in the **Digital**
layout. A station you logged on the same band and mode within 10 minutes
always waits. So FT8 and then FT4 with one station counts as a repeat.

If you typed `127.0.0.1` as the WSJT-X address before, NereusSDR now listens
on this computer only. If WSJT-X runs on another computer, choose **Another
computer**.

### Spots

On the **Spots** page, set up the **DX cluster** with **Server**, **Port** and
your callsign, then **Save and connect**. The cluster and WSJT-X have no
encryption, and no password is sent to them.

**POTA** needs nothing. For summit names, download `summitslist.csv` from the
SOTA website and use **Choose summits file...**. **SOTAwatch spots** is off
and cannot be turned on: SOTAwatch has not given NereusSDR permission.

## Questions from Wavelog

When NereusSDR cannot decide, it asks. The **Sync** button shows how many
questions wait. Nothing is changed or removed until you answer.

[![Sync and history, with one contact changed both here and in Wavelog](images/logbook-question.png)](images/logbook-question.png)

- **Changed here and in Wavelog.** Click the right value on each line, or use
  **Use all from here** or **Use all from Wavelog**. Then **Save to both
  logs**.
- **Deleted in Wavelog.** Choose **Keep, and put back in Wavelog** or
  **Delete here too**.
- **Is this the same contact?** Choose **Yes, keep one** or **No, keep both**.
- **Wavelog may have been replaced or filled again.** Many contacts no longer
  match. Check the address. If it is the right Wavelog, click
  **Compare both logs again**.
- **Contacts are different in Wavelog now**, 20 or more. If you corrected them
  there on purpose, click **Use Wavelog's details here**. If an old backup of
  Wavelog was restored, click **Compare both logs again**.

The iPhone and iPad show these questions too. Tap **Look**.

## Look at your log

- **Awards** shows countries (DXCC), Worked All States, CQ zones, continents,
  grid squares, prefixes, islands, US counties, parks and summits. Click a
  figure or box to see its contacts. **Only what I still need** hides the
  rest. Each award says which confirmations count.
- **Confirmations** shows cards you might ask for, and confirmations that
  match no contact. **Ask** only marks a card as requested in your log.
  Nothing is sent. It can also save a picture of your own QSL card.
- **Map** draws your contacts on a world map or by beam heading. Contacts with
  no grid square are hollow, at their country. Click a spot to tune to it.
- **Stats** counts by band, hour, day, year, mode, country and distance.

## Chase spots and send one

**DX chase** has **On the air** and **Alerts**. Spots are colored by what you
need. Click one to tune and fill in the form. It does not tune while the slice
is locked or the radio is transmitting. **Next needed** tunes to the best spot
on your band. **Add alert** tells you when a callsign, prefix, country or need
is spotted. Alerts are kept on each computer.

The **Band map** in the logbook window shades your slice's own filter, in any
mode, and follows it when you change it.

**Color spots by DXCC history** in Spot Hub now starts on once your log has
contacts. A choice you saved is kept.

To send a spot, click **Spot...** on the form. You see the exact line that goes
out. Nothing is sent until you press **Send spot**.

[![The spot window showing the line to be sent, with DX cluster, POTA and SOTAwatch](images/logbook-send-spot.png)](images/logbook-send-spot.png)

**Send spot** goes to the DX cluster only. For POTA and SOTAwatch,
**Copy and open** copies the details and opens their page. You finish and send
the spot there. NereusSDR found no public way to send a POTA spot, and SOTA's
terms do not allow a new program to connect without written permission.

## Contests

The logbook knows CQ World Wide (SSB and CW) and ARRL Field Day.

1. Open **Contest** and click **Start...**. Enter your callsign, your zone or
   class and section, and your power and bonus points.
2. Log as usual. The form asks for the exchange and shows what you send and
   your contact number. **DUPE** warns you of a repeat.
3. Click **End** when you are done. **Export Cabrillo...** makes the file.

The Core numbers the contacts, so two computers never share a number. If the
Core cannot be reached, contacts are saved without a number, and you cannot
change or end the contest until it is back. Check the Field Day file before you
rely on it. ARRL takes Field Day entries on its own web page.

## Parks and summits

Open **Parks and summits**.

[![The Parks and summits layout during a park activation, 7 of 10 contacts](images/logbook-parks.png)](images/logbook-parks.png)

1. Choose **Parks (POTA)** or **Summits (SOTA)**.
2. Enter your park or summit and your grid square there. Click **Activate**.
   Contacts you log now are marked with it. If you leave the grid empty,
   they carry no grid square of yours, also when **Logging from** or WSJT-X has
   one.
3. **Spot myself...** tells others where you are.
4. Click **Finish** when you are done, here or beside **Activating** where you
   log contacts. Until then every contact is marked, also after a restart. Then
   **Export for POTA...** or **Export for SOTA...**. Upload the file on the
   program's own website.

A park needs 10 contacts in one UTC day. A summit needs 4 different callsigns.
**Export chaser log for SOTA...** covers summits you worked from home. When
hunting, enter **Their park** or **Their summit**.

## iPhone and iPad

The app needs a Core that has the logbook. It keeps its own copy of the log, so
it works with no signal. What you log or change is sent when the connection
returns. With no signal when you open the app, tap **Open its logbook** under
**Your Cores**.

[![The iPhone new contact sheet with a callsign, reports, what is known about the station, PTT and Log contact](images/logbook-iphone-entry.png)](images/logbook-iphone-entry.png)

### Log a contact on iPhone and iPad

1. On the radio screen, tap **LOG**. Or open **Tools > Logbook** and tap
   **Log a contact**, or **+ Log** on the iPad.
2. Type the callsign and reports. QRZ and your log fill in the rest.
3. Tap **Log contact**. A message then offers **Undo** for a few seconds.

Frequency and mode follow the radio. Choose **Another radio** to type them. In a
split, the frequency you listen on is saved too, when it is on the same band.
RIT is not counted. In DIGU and DIGL, choose FT8, FT4, RTTY or PSK31. In NORA V2,
PACE V1 and MONDRIAN the contact is logged as digital voice, and **Note** is
filled with the mode's name until you type your own.

**PTT** beside **Log contact** works like the PTT **Hold** button elsewhere: it
transmits.

On an iPad, **LOG** is under **ATT**, and a **Log** panel can sit under the
S-Meter. On a small iPad held upright, the logging card can cover the transmit
meters. The TX panel still shows power and SWR. Where there is no room for
**LOG**, for example under an open menu, it waits until there is.

### The Logbook

**Tools > Logbook** has **Contacts**, **Activate**, **Awards** and **Map**.
Search or filter by band. Open a contact to **Edit** or **Delete contact**.
Before a contact is deleted, a question says when it is deleted from Wavelog
too.
**Changes** lists what changed, with **Undo**.

On **Activate**, enter the park or summit and the **Grid** there, then tap
**Start**. If you leave **Grid** empty, contacts carry no grid square of yours,
unless **Log from where this phone is** (on an iPad, **iPad**) is on. **Spot myself** shows the exact
line before anything is sent.

On the iPad, the list stands beside the chosen contact, which has **Edit**,
**Log again** and **Spot**. **Select** ticks several contacts to **Share** them
as an ADIF file or **Delete** them. **Delete** asks first, and says when they
are deleted from Wavelog too. During an activation, the logging form
stays open beside it.

[![The iPad logbook with the contact list on the left and the chosen contact with Edit, Log again and Spot on the right](images/logbook-ipad.png)](images/logbook-ipad.png)

### Settings

Tap the gear in the Logbook, or open **Setup > Logbook**. You can show or hide
**LOG** and the iPad's **Log** panel, keep the form open after logging, log from
where this device is, and suggest parks and summits nearby. Only your grid
square is saved. You can sign in to QRZ lookups and turn Wavelog, QRZ logbook
and eQSL on or off. Set up the Wavelog, QRZ logbook, eQSL and LoTW sign-ins on a
computer.

Contests, the log check, QSL cards and ADIF import are done on the desktop.

## Limits

- LoTW, QRZ, eQSL, POTA, SOTAwatch, a DX cluster, WSJT-X and a real radio have
  not been tried yet.
- QRZ, eQSL and LoTW never get your corrections or deletions.
- POTA and SOTAwatch spots are finished on their own pages.
- SOTAwatch spots do not come in.
- LoTW sending needs TQSL and an open NereusSDR.
- An older version cannot open the upgraded log.

If you ask for help, **Tools > Support Bundle...** includes counts and kinds of
problems from the logbook. It does not include your contacts or sign-ins.

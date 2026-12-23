# Recordings, the voice keyer and the Digital Spectrum Recorder

NereusSDR 2026.12.0 can record your contacts, send a recording on the air,
hold eight voice messages, and take you back in time on the band. The Core
makes and keeps every recording. A desktop window, an iPhone or an iPad shows
them and controls them, so every device signed in to the same Core sees the
same list.

These features need a 2026.12.0 Core. A window or phone on an older Core shows
the controls grayed, with **This Core needs an update for recordings.** A
desktop window running its own radio (not through a Core) has recordings too.

## Record a contact

Each slice flag has a column of round buttons: close, lock, **Record**,
**Play**, then the more button at the bottom. Slice A has no close button.

1. Press **Record** on the slice you are working. It blinks red, with the
   running time beside it.
2. Transmit as usual. While you are keyed, **+ your voice** shows beside the
   time, and your transmitted voice goes into the recording. It sounds the way
   MON plays it.
3. Press **Record** again to stop. A **Kept** notice shows under the flag for
   about 6 seconds with the name, the length, why it stopped, and **Play**.

<figure class="screen"><a href="/assets/img/guides/2026-12-recordings-flag.png" aria-label="Open the full slice flag screenshot"><img src="/assets/img/guides/2026-12-recordings-flag.png" alt="A slice flag on 7.240.000 LSB while it records: the red Record button in the column of round buttons at its left edge, the running time 0:13 beside it, and Play below" loading="lazy"></a><figcaption><b>Record and Play on the slice flag</b><span>Record blinks red with the running time while the slice records.</span></figcaption></figure>

Any device can stop a recording that any device started. Each slice records
on its own, so two slices recording at once make two files. If the disk fills,
the recording stops, is kept up to that point, and the flag says **Stopped:
the disk is full**.

### Let it start and stop by itself

Open **File > Settings... > Cores > Recordings** (on the phone or iPad,
**Setup > Recording settings**).

- **Start recording by itself when I transmit** is off at first. While it is
  on, **Record** shows a hollow red ring and waits for you to transmit. Keying
  starts a recording on the slice you transmit on.
- **Stop by itself after** a number of minutes **with nothing heard and no
  transmit** is on at first, after 2 minutes. You can set 1 to 60 minutes.

### How recordings are named

A recording is named when it stops, for example
`2026-11-15 1432Z 7.236.400 LSB K4ABC.mp3`: the date, the UTC time, the
frequency, the mode and the other station's call. The call comes from
Roundtable: the station heard longest on that slice while you recorded,
leaving out your own call. With Roundtable off, or nobody named, the name has
no call.

## Play back a recording

1. Press **Play** on the flag to play that slice's latest recording. While it
   plays, the desktop shows a blue stop square with the frequency, call and
   time.
2. Press **Play** again to stop.
3. For older ones, right-click **Play** on the desktop flag. You get the
   slice's last eight, **All recordings…**, **Show in Finder** (Explorer on
   Windows, the folder on Linux) and **Recording settings…**. On the phone,
   tap **Others** on the playing bar.

A recording plays only through the speakers of the device that pressed
**Play**. Other devices on the Core stay quiet.

## Send a recording on the air

1. Start a recording playing on this device.
2. Key with **MOX** or PTT. The recording goes out instead of your mic, from
   where it was playing, at a fixed level whatever your mic gain is. You hear
   it through MON, and the label turns red with **ON AIR**.
3. Unkey. It comes back to your speaker and keeps playing from the new spot.

If it ends while you are still keyed, your mic takes over and the radio stays
keyed until you let go. **TUNE**, VOX and CW do not send it. Only the device
that keys sends its own playback.

While a recording goes out, EQ, compressor, leveler, CFC and phase rotator are
off. To keep any of them on, use **Playing back** in Recording settings. Your
own transmit settings come back unchanged afterward.

## Find, rename and delete recordings

On the desktop, open the **Recordings** panel from **Containers > Applets >
Recordings**. It shows the six latest, each with a play button, and a red row
while a slice records. Right-click a row for **Play**, **Rename…**, **Save a
copy here…**, **Show in Finder** and **Delete…**.

**All recordings…** opens the Recordings window: what is kept on the Core and
its free space, a filter (**All**, **Contact**, **Whole pan**, **Sound**),
search, and a table you can sort by any column. On the phone or iPad, use
**Tools > Recordings**.

<figure class="screen"><a href="/assets/img/guides/2026-12-recordings-panel.png" aria-label="Open the full Recordings window screenshot"><img src="/assets/img/guides/2026-12-recordings-panel.png" alt="The Recordings window: totals for what is kept on the Core and its free space, the All, Contact, Whole pan and Sound filters, a search box, and a table of recordings with when, kind, frequency, mode, call, name, length and size, above Play, Rename, Save a copy here, Show in File Explorer and Delete buttons" loading="lazy"></a><figcaption><b>The Recordings window</b><span>Filter, search, sort and manage everything kept on the Core.</span></figcaption></figure>

- A rename changes the name on every device.
- **Save a copy here** downloads a copy to this computer or phone. The
  original stays on the Core.
- **Delete** always asks first, and cannot be undone.

## Recording settings

Desktop: **File > Settings... > Cores > Recordings**. Phone and iPad:
**Setup > Recording settings**. Here you choose whether your own voice is
kept, how loud each side is in the recording, whether the two sides are put
together or apart, MP3 or WAV (the page shows the size per hour), and which
disk keeps them. The levels do not change your speakers. An SD card is fine for
recordings. A Core without an MP3 encoder offers WAV only and says so.

<figure class="screen"><a href="/assets/img/guides/2026-12-settings-recordings.png" aria-label="Open the full Recordings settings screenshot"><img src="/assets/img/guides/2026-12-settings-recordings.png" alt="The Recordings page under File, Settings, Cores, with the groups What the Record button keeps, Starting and stopping, Files, Where they are kept, and Playing back. This Core saves WAV and says it has no MP3 encoder" loading="lazy"></a><figcaption><b>Recording settings</b><span>File > Settings... > Cores > Recordings. The settings belong to the Core.</span></figcaption></figure>

## The voice keyer

The voice keyer holds eight messages, M1 to M8, each up to 2 minutes, kept on
the Core.

### Record a message

1. Open the **Voice keyer** panel from **Containers > Applets > Voice keyer**,
   or press **VOICE** in the transmit row beside TUNE and MOX and choose
   **Voice keyer panel ›**. On the phone or iPad, open **Tools > Voice Keyer**.
2. On desktop from 2026.12.2, set **Record level** before starting.
   The default **0 dB** keeps the original level. This affects only new
   microphone messages. Existing clips, imported files, contact recordings
   and the live microphone keep their levels.
3. Press **Record**, then click the message to record into.
4. Speak, then press **Stop**. If the desktop meter reaches the end,
   lower **Record level** and record again. The control locks during
   recording. Each new panel starts at 0 dB.

Messages are recorded from the mic before processing, so each send gets your
current mic gain, EQ, compressor and other transmit settings. On the desktop,
recording needs this computer's mic as the transmit source. **Import WAV…**
fills the first empty message from a WAV file. To check a message locally,
right-click it and choose **Listen on your speaker**. A normal click
transmits the message. The menu also offers **Rename…**, **Load WAV…**,
**Save as WAV…** and **Clear**.

<figure class="screen"><a href="/assets/img/guides/2026-12-voice-keyer.png" aria-label="Open the full Voice keyer panel screenshot"><img src="/assets/img/guides/2026-12-voice-keyer.png" alt="The Voice keyer panel: Record and Stop buttons, the eight messages M1 to M8, the Rpt button with its wait in seconds, and Import WAV" loading="lazy"></a><figcaption><b>The Voice keyer panel</b><span>Eight messages kept on the Core. This earlier panel predates Record level.</span></figcaption></figure>

### Send a message

1. Click a message in the panel, or press **VOICE** and choose one. The radio
   keys, sends the message and unkeys at the end.
2. While it goes out, **VOICE** turns red, shows the message and time (for
   example **M2 0:01**) and fills from left to right.
3. To send it again and again, turn on **Repeat** (**Rpt** on the panel) and
   set the wait. It sends, waits
   (**M2 again in 5 s**) and sends again.

From the keyboard:

- **F1** to **F8** send M1 to M8 in voice modes, and CW messages 1 to 8 in CW
  modes.
- **Ctrl+Shift+F1** to **F8** always send voice messages.
- **Ctrl+F1** to **F8** always send CW messages.

The keys do nothing while you type in a text box. You can change them on
Setup's Keyboard page.

### Stop a message

Press **VOICE**, Escape, PTT or **MOX**. Any of them stops the message and
unkeys. On the phone, tap **VOICE** or PTT.

An empty message opens the panel instead of keying. In CW, a voice message is
refused and the radio does not key. When another station holds transmit,
sending is grayed with **Take transmit**.

## Go back in time with the Digital Spectrum Recorder

The Digital Spectrum Recorder keeps the band on the Core's disk in a loop, like
a DVR for television, so you can go back on the pan and hear any signal that
was there.

1. Drag the time strip beside the waterfall back and let go. The pan's slice
   plays from that moment, on the frequency it is tuned to.
2. To hear another signal, tune the slice: click the signal, use the dial, or
   type a frequency. It plays from the moment you are at.
3. The waterfall scrolls with the sound, the spectrum shows the past, **PAST**
   shows on the pan, and the S-meter follows. Roundtable says **Paused while
   you listen to the past.**
4. Press the red **LIVE** to return to live sound on the frequency you were on
   before.

<figure class="screen"><a href="/assets/img/guides/2026-12-dsr-rewind.png" aria-label="Open the full rewound waterfall screenshot"><img src="/assets/img/guides/2026-12-dsr-rewind.png" alt="A panadapter whose waterfall has been dragged back in time, with the red LIVE button and the SAVE button" loading="lazy"></a><figcaption><b>Back in time on the waterfall</b><span>LIVE returns to the present; SAVE keeps a stretch.</span></figcaption></figure>

If it cannot play, the waterfall says why. **Nothing was kept at this
frequency then.** means the recorder was running, but not over that
frequency.

The hours map beside the time strip shows every kept hour, newest at the top.
Click or drag it to jump. Your own transmissions are kept too, so a replayed
contact has both sides.

### Transmit while you are back in time

Key with PTT or **MOX** while rewound and every rewound slice goes live, on
the frequency it was playing. You can call the station you went back to hear.

### Save a stretch

1. Press **SAVE** above the hours map. A yellow bracket marks 10 minutes. Drag
   its ends or its middle.
2. Check the times, the length and the sizes in the box.
3. Choose **Save stretch (whole pan)**, **Save sound only (MP3)** (or
   **(WAV)**, following your Files choice in Recording settings), or
   **Cancel**.

A whole-pan stretch appears in Recordings and opens on the waterfall to replay
like a rewind, any station on it. Saved stretches are never erased by the
loop.

### Recorder settings

Desktop: **File > Settings... > Cores > Digital Spectrum Recorder**. Phone and
iPad: **Setup > Digital Spectrum Recorder**. Here you turn it on or off,
choose the disk and set the size limit. It uses up to 10 GB at first. It stays
off on a Core whose only disk is an SD card, and starts off in a desktop window
running its own radio.

<figure class="screen"><a href="/assets/img/guides/2026-12-settings-dsr.png" aria-label="Open the full Digital Spectrum Recorder settings screenshot"><img src="/assets/img/guides/2026-12-settings-dsr.png" alt="The Digital Spectrum Recorder page under File, Settings, Cores: the Keep the waterfall and sound so you can rewind switch with its status, the disk, a 10 GB size limit with how long it holds, a bar of what is recording now, erased next and kept, saved stretches, and the Erase what is kept now button" loading="lazy"></a><figcaption><b>Digital Spectrum Recorder settings</b><span>Choose the disk and how much of the band it keeps.</span></figcaption></figure>

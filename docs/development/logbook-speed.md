# Speed of the station logbook with a large log

`tests/bench/logbook_bench.cpp` measures the station logbook with 100,000
contacts. It is not a test: neither `all` nor ctest has it, and it fails for no
figure, only when something does not work.

The contacts are invented, by `tests/data/logbook/make_invented_log.py`: 25
years, about 4,800 stations and the same mixture as the small invented log.
Wavelog and the radio are stand-ins on the same computer. The second device is
in the same program, so its figures leave out the network.

## Running it

Run it with nothing else building, and write down the machine and the revision.

```
python3 tests/data/logbook/make_invented_log.py --contacts 100000 --out /tmp/large.adi
cmake --build build --target logbook_bench
home=$(mktemp -d)
env HOME=$home CFFIXED_USER_HOME=$home NEREUS_TEST_HOME=$home QT_QPA_PLATFORM=offscreen \
    build/tests/logbook_bench --log /tmp/large.adi
```

It does not start without a test home. `--only form,search` measures only those
parts; the names are `upgrade`, `window`, `form`, `search`, `awards`,
`statistics`, `devices` and `wavelog`. `--layout Awards` keeps the windows to
that one. `--only map` measures the drawing of the map. It goes by itself,
because it draws two pixels a point as a Retina screen does, and the other parts
draw one. The import always runs, because the rest
needs its log. `--keep file` leaves the imported log in a file, and `--have
file` compares that one with Wavelog without the import.

Each line has the middle figure and the worst, how many times it was measured,
and the computer's load at that moment. Most parts take about a minute or less.
The import, Review's check and the comparison with Wavelog take longer because
each goes through all 100,000 contacts.

## What is measured

| What | From | To |
| --- | --- | --- |
| Key press | the key goes to the callsign field, with the Operate layout open | the letter is on screen, and what the log has of that callsign |
| Filter | the filter is set in the Log panel | its first rows are on screen |
| Search | the last letter is typed, with the panel's own wait for more letters | its first rows are on screen |
| Search on the phone | the last letter is typed in the Logbook page's search box, at 150 ms a letter. The page does not wait for more letters | its first rows are laid out |
| Save | Enter in the form | the contact is in the log and the form is empty |
| Window open | the window is made, in each layout, with its real panels | the log has answered every panel. For Review, the contacts are in its table |
| Window open: the longest its thread was held | the same | the longest time that thread did not get back to its other work, such as a radio that a Core in the same program runs |
| Map, dragged | the pointer moves with the button down, in the Map layout at 1512 x 869 points | the map is drawn again |
| Map, replayed | "Play my log" goes a step further | the same |
| Review's check | the same | every contact has been checked, a few at a time behind the window |
| Awards, statistics | another award or other contacts are chosen | all of the panel's figures are on screen |
| A contact on another device | it is saved on one connected device | the other device's copy has it |
| Snapshot | a new device connects | its copy is whole |
| Snapshot, cut off | it connects again after half the pages | its copy is whole. Until then it shows none of it |
| Import | the file is chosen in the import window | the preview, and then the last contact added |
| Comparison with Wavelog | the first look at 100,000 contacts there, a few hundred of them different | its result |
| Upgrade | a version 1 log is opened | it is version 2, with its safety copy made |

A copy that is cut off starts again from its first page, because its pages only
fit together when the log was read in one go.

## Figures

Machine: MacBook with an Apple M5 Max, 18 processors, macOS 27.2, Qt 6.11.0.
Date: 2026-12-24. Revision: fa970b69a, and fbfdd19ea for the map, which was
made faster there. The phone's app is the same in both.

The load was about 6 at the start, mostly the system's own background work.
From about the "one year" filter on, another program raised it to between 9 and
18, so the search, awards, statistics, connected device, snapshot and Wavelog
figures are on the slow side. The map was measured at a load of about 10.5.

| What | Target | Middle | Worst |
| --- | --- | --- | --- |
| Key press: the letter | under 50 ms | 1.2 ms | 5.5 ms |
| Key press: worked before | under 50 ms | 4.7 ms | 52 ms |
| Filter, eight kinds | under 200 ms | 4.9 to 88 ms | 175 ms |
| Search, with the wait for more letters | under 200 ms | 133 ms | 182 ms |
| Save | under 100 ms | 4.4 ms | 11 ms |
| Window open, Operate | under 1 second | 341 ms | 658 ms |
| Window open, Map | under 1 second | 118 ms | 119 ms |
| Window open, Digital | under 1 second | 298 ms | 356 ms |
| Window open, DX chase | under 1 second | 481 ms | 553 ms |
| Window open, Contest | under 1 second | 297 ms | 311 ms |
| Window open, Parks and summits | under 1 second | 296 ms | 303 ms |
| Window open, Review | under 1 second | 196 ms | 262 ms |
| Window open, Awards | under 1 second | 440 ms | 486 ms |
| Window open, Stats | under 1 second | 391 ms | 439 ms |
| Review's check of the whole log | none | 55.2 s | |
| Map, dragged | 33 ms | 11 ms | 14 ms |
| Map, dragged when three times larger | 33 ms | 9.1 ms | 16 ms |
| Map, a step of the replay near its end | 33 ms | 1.1 ms | 1.1 ms |
| Map, a step of the replay that adds dots | 33 ms | 21 ms | 22 ms |
| Awards | under 1 second | 44 ms | 131 ms |
| Statistics | under 1 second | 231 ms | 666 ms |
| A contact on another connected device | under 5 seconds | 149 ms | 562 ms |
| Search on the phone, in the simulator | under 300 ms | 84 ms | 527 ms |
| Snapshot to a new device | finishes | 23.9 s | |
| Snapshot after it was cut off | finishes | 22.3 s | |
| Import of 100,000 contacts: reading and comparing | none | 5.2 s | |
| Import of 100,000 contacts: adding | none | 46.6 s | |
| Comparison with Wavelog | none | 94.3 s | |
| Matching them as shown | none | 101.9 s | |
| Upgrade of a version 1 log | none | 2.9 s | |
| Raspberry Pi 5 | | pending Task 37 | pending Task 37 |
| Oldest iPhone | | pending Task 37 | pending Task 37 |

How long opening the window holds its thread was measured on Windows on
2026-12-27: Windows 11, 24 processors, Qt 6.11.0. The window waits for the log
without holding the thread. The middle figure of each layout was 10 to 50 ms,
and the worst of nine layouts, five times each, was 81 ms. The windows took
0.3 to 1.1 seconds to be complete. Other programs were being built meanwhile.

Two worst cases are not inside their targets: "worked before" took 52 ms once in
56 key presses, and the search on the phone took 527 ms once in 15. Every middle
figure is inside its target.

The map's target of 33 ms is for the middle figure, as smooth dragging needs.
Before fbfdd19ea, dragging took 36 ms and a step of the replay 43 ms. The
invented log has only 944 dots on the map, because its stations share few grid
squares. A log with many more squares takes longer for a step that adds dots.

The search on the phone was measured in an iPhone 17e simulator with iOS 27.2, on
the debug build compiled with a release build's optimization. The load went from
6 to 14 meanwhile. It was measured with a test that is not kept in the app. The
other two searches for the word that took 527 ms took 51 and 117 ms, and the
cause of the slow one is not known. At 300 ms a letter the middle was 79 ms and
the worst 202 ms.

## Beside the receive audio

```
env HOME=$home CFFIXED_USER_HOME=$home NEREUS_TEST_HOME=$home QT_QPA_PLATFORM=offscreen \
    build/tests/logbook_bench --log /tmp/large.adi --audio
```

This opens no audio device, but it does time audio work, so the computer has to
be quiet. A receiver is fed at 192 kHz as the audio tests feed one, on time and
at the program's own priority, and WDSP counts the blocks that were late. A
Protocol 1 connection hears a stand-in radio on its own thread, and the longest
time it went without I/Q is noted. That is done during the import, during the
comparison with Wavelog, and after each for as long without it. It takes twice
as long as the import and the comparison, because a rare long wait needs the
same time to show on both sides.

Target: neither the late blocks nor the longest wait is worse than without the
logbook's work.

| During | Late blocks | Longest without I/Q |
| --- | --- | --- |
| Import | 0 of 36,189 | 11.4 ms |
| As long without it | 0 of 36,189 | 14.6 ms |
| Comparison with Wavelog | 0 of 45,625 | 14.6 ms |
| As long without it | 0 of 45,626 | 11.6 ms |

Measured on 2026-12-24 at fa970b69a on the same Mac, with a load between 6 and
10. No block was late in any part. The longest wait was 3 ms longer during the
comparison than after it, and 3 ms shorter during the import than after it. That
is the same size as the difference between the two quiet parts.

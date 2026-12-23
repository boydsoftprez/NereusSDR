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
that one. The import always runs, because the rest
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
| Save | Enter in the form | the contact is in the log and the form is empty |
| Window open | the window is made, in each layout, with its real panels | the log has answered every panel. For Review, the contacts are in its table |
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

Build: not measured yet. Machine: not measured yet.

| What | Target | Middle | Worst |
| --- | --- | --- | --- |
| Key press in the form | under 50 ms | not measured yet | not measured yet |
| Filter | under 200 ms | not measured yet | not measured yet |
| Search | under 200 ms | not measured yet | not measured yet |
| Save | under 100 ms | not measured yet | not measured yet |
| Window open | under 1 second | not measured yet | not measured yet |
| Review's check of the whole log | none | not measured yet | |
| Awards | under 1 second | not measured yet | not measured yet |
| Statistics | under 1 second | not measured yet | not measured yet |
| A contact on another connected device | under 5 seconds | not measured yet | not measured yet |
| Search on the phone, in the simulator | under 300 ms | not measured yet | not measured yet |
| Snapshot to a new device | finishes | not measured yet | |
| Snapshot after it was cut off | finishes | not measured yet | |
| Import of 100,000 contacts | none | not measured yet | |
| Comparison with Wavelog | none | not measured yet | |
| Upgrade of a version 1 log | none | not measured yet | |
| Raspberry Pi 5 | | pending Task 37 | pending Task 37 |
| Oldest iPhone | | pending Task 37 | pending Task 37 |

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
| Import | not measured yet | not measured yet |
| As long without it | not measured yet | not measured yet |
| Comparison with Wavelog | not measured yet | not measured yet |
| As long without it | not measured yet | not measured yet |

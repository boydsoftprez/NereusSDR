# The logbook against a real Wavelog

`run.sh` starts a throwaway Wavelog 3.2.6, runs `wavelog_live_check` against it and takes everything down again. It
shows that the station logbook, and the stand-in that the other tests use (`tests/fakes/FakeWavelogServer`), do what a
real Wavelog does. It is run by hand, when the Wavelog code changes or a new Wavelog is to be supported. Nothing builds
or runs it by itself.

```
docker pull ghcr.io/wavelog/wavelog:3.2.6    # Once, by you. run.sh downloads nothing.
docker pull mariadb:11.8
cmake --build build --target wavelog_live_check
tests/live/wavelog/run.sh                    # All cases, about 2 minutes.
tests/live/wavelog/run.sh build aLostReply   # Only some, by the names in the program.
```

## What it may touch

- It publishes Wavelog on 127.0.0.1 only, on a free port. The database is not published, and the network has no way
  out: Wavelog cannot download anything or tell anybody.
- `run.sh` refuses `WLTEST_ADDRESS` with anything but 127.0.0.1. The program refuses any address but
  `http://127.0.0.1:<port>`, and any database but the container that `run.sh` made.
- The user, the passwords and the keys are made up for each run and are never shown. All contacts are invented.
- Containers, network and volume are named `nereus-wltest-<run>-...`. `run.sh` removes those of its own run, by name,
  also after a failure or Ctrl-C. This shows whether anything is left:

```
docker ps -a --filter name=nereus-wltest-
docker network ls --filter name=nereus-wltest-
docker volume ls --filter name=nereus-wltest-
```

`run.sh` sets Wavelog up with its own installer, but without the last step, which downloads the list of countries. The
program enters the few callsign prefixes that it needs.

## How it works

`standInAnswersAlike` sends more than 100 requests to Wavelog and to the stand-in and compares status, error and every
field that comes back. The other cases run the logbook itself. Between it and Wavelog is a small relay that counts the
requests and can drop an answer. What somebody does at Wavelog's own screen is done with another key.

## Findings, Wavelog 3.2.6 on 2026-12-23

These differed from what the stand-in did. The stand-in does them now, and what the logbook had to learn is in the last
column. Paths are below `/index.php/api/v2/`.

| Request | What came back | The logbook |
|---|---|---|
| `POST qso` with `state` of 80 letters, or `PATCH` with `band` of 300 | 500 `internal_error`, "Internal server error", and nothing stored. In Wavelog's log: `Data too long for column`. The database of the container is strict. | Sends as much as fits, and notes in the contact's history what Wavelog did not keep. Before, it said "Wavelog does not answer" and tried for ever. |
| `POST qso` with `srx` 99999999999, `PATCH` with `srx` "abc" | 500 `internal_error` | Leaves the number out, and notes it |
| `PATCH {"cqz": ""}` | 500 `internal_error`, `Incorrect integer value: ''` | Sends `null` to take a number away |
| Any contact that fails with a 500 each time, for another reason than these | Only seen with the stand-in | After three tries it is listed as rejected, with a reason, and the others go on |
| `PATCH` with `qso_date` 2026-01-31, `time_on` 23:58, `time_off` 01:03 | 200, and the end is 2026-01-31 01:03, before the start. Only an end in the first hour counts as the next day. | Does not send such times. Everything else goes, and the contact is listed with "Correct the times in Wavelog". |
| `PATCH {"mode": ""}` | 200, and the mode is `AM` | Never sends an empty mode, band or callsign |
| `POST qso` with `call` "K1.ABC" | 400 `validation_error`, the words are in `details.validation` and `message`, with `&#039;` for an apostrophe | Shows the words as plain text |
| `POST qso` with `call` "K1", or `PATCH` | 201 and 200. One letter to 30 are a callsign. | |
| `POST qso` with `prop_mode` "XYZ" or `sat_mode` "??" | 400 `validation_error`, also with `PATCH` | Listed as rejected |
| `POST qso` with `gridsquare` "ZZ99" | 201, and the grid is empty. `PATCH` refuses it with a 400. | Noted in the history |
| `POST qso` with `state` "ct" | 201, and it is "CT". `sota_ref`, `sig`, `srx_string` and the like stay in small letters, unlike with `PATCH`. | Capital letters of a state are no difference |
| `POST qso` with `qsl_rcvd` "V" | 201, and it is "Y". `PATCH` keeps the V. | Noted in the history |
| `POST qso` with `band_rx` and no `freq_rx` | 201, and `freq_rx` is `null`. Nothing is made up for it. | |
| `POST qso` with a band without a frequency | 201, and the frequency is the usual one of the band. Without such a band 400, in `details.validation`. | Known before, and not taken into the log |
| `PATCH {"freq": ""}` | 200, and it is "0" | Known before |
| `POST` and `PATCH` with `tx_pwr` 12.34567 | 12.346 | Noted in the history |
| `POST qso` with `band` "20M" | 201, and it is "20m" | |
| `PATCH` with `qso_date` 2026-02-31 | 200, and it is 2026-03-03 | The log has no such dates |
| Fields that `POST` was not given | "" for words, `null` for numbers, dates, `submode`, `freq_rx` and `gridsquare` | |

The rest was as expected: add, correct and delete; looking for new contacts and comparing all of them; a lost answer to
each of the three; a duplicate; the first look; each missing permission; a key of version 1; a log that was emptied and
imported again; old numbers that stand for other contacts; undo of a match and of contacts that came from Wavelog; a card
with its date; a satellite contact and one with a band only; and 12,000 contacts, four in each second, read in 12 pages.

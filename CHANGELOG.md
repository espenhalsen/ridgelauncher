# Release notes

## 1.0.0

1 January 2027. Ten languages, a chooser for them on Ridge's page, and what the first day in the car asked for.

| | |
|---|---|
| Package | `31667039SA.vbf`, 479,800 bytes |
| SHA-256 of the package | `40e9cb3cbeb0c2d0d6b1ddd2dcb64a15867912c12ab5e53ed6d34f79349206dc` |
| SHA-256 of the program inside | `27167cc9cc08cd2c3223db7a29aed40d37bc10a6a62dcea2480816260b9e23d3` |
| Tested on | Volvo V90, model year 2020, Sensus Connect (IHU 3.2 by Volvo's own table), car software 5.1.17 |

Read [Installing Ridge](docs/install.md) and [Safety](docs/safety.md) before you install it. Installing removes the car's Gracenote music database. Volvo's own free update is reported to put a database back. It is not the database our car was delivered with.

**Coming from 0.10.0?** Take it out of the car before you put this one in. [Installing Ridge](docs/install.md#coming-from-version-0100) says how, and what the car answers when you do.

### What is new

- **Ten languages.** English, Dansk, Deutsch, Español, Français, Italiano, Nederlands, Norsk, Suomi and Svenska. Ridge starts in English. A button with a flag at the foot of its page opens the list, and your choice is kept from then on. The two lines on Ridge's tile follow it.
- **A stick for the logs gets the logs and nothing else.** A USB stick with an empty folder named `RIDGE` used to get a report of the head unit as well when it was in the car at a start, and that report holds the car's VIN. Now such a stick gets Ridge's logs only. The report is written only when the folder holds a file named `unit.txt`.
- **Unplugging because Ridge asked is not held against the map.** When the phone connected before Ridge was ready, the page asks you to unplug it and plug it in again. Doing so within twenty seconds used to count against the map behind the wheel, and twice in a row switched it off. It no longer counts.
- **A page that could fall one step behind.** The logs of the first day held a rare warning from the car's Qt that we did not understand. A machine reader found a likely cause in Qt's own source: the page's half-second tick could arrive in the middle of Ridge handing the page a new state, the second one was refused, and the page then showed the state before until something changed again. Ridge no longer does that, and the made-up head unit of the tests can now behave as the car's Qt does. Whether the warning is gone from the car's own log has not been read yet.
- **The count of failures.** The two small faults named in the notes of 0.10.0 are fixed, each with a test.
- **The sentence at a pause** said that the car was as from the factory, which was more than holds. It now says: "Something went wrong twice in a row. Ridge changes nothing until you start it again."

### For those who build packages

The count of files at the head of a package's descriptor is written in hexadecimal from this version. The car's installer reads it that way, and gives the whole file up when it finds fewer records than the count says. Up to nine files the two ways of writing are the same two signs, which is why nothing showed before: this is our first package with ten. The first package we made of 1.0.0 said ten in decimal, the car read sixteen and answered that it could not read the file. We found the reason by reading the car's own installer. The inspector in `tools/ihupack` now reads the count as the car does, and a package whose count and records disagree cannot be built.

### How it was tried

At the desk:

- 1,406 tests on a PC, most of them against a made-up head unit.
- Sixty rules of the new code were broken on purpose, one at a time. A test noticed 59, and the build itself refuses the last. Two were not noticed at first, and the tests for them were made sharper.
- Four independent machine readers, none of which had written what it read: one read the texts in all ten languages, one the changes to the count of failures and to the stick, one the page against the car's Qt, and one the fixes that came out of the first three.
- Every page was drawn in each of the ten languages, at the car's width and narrower, with the car's own type. Every text has room, and the type has every letter the ten languages use.
- Six drives were rehearsed against the made-up head unit, one after the other, each meeting what the one before had left.

In the car: version 1.0.0 was installed in the V90 on the day of its release, after 0.10.0 had been taken out, and the owner went through the whole app there: the chooser and several of its languages, CarPlay at full height and the map behind the wheel, both switches off and on, and the language kept over a restart of the car. Its logs have not been read yet. So what is new in this version is known from the car by that one trial, and not yet from a log.

### Not yet read from the car's logs, or not tried in a car

- Whether the page's rare warning is gone.
- That a stick with an empty `RIDGE` folder gets the logs and no report. It is tried on a PC.
- That unplugging when the page asks for it is not counted.
- The pause after two failures. Nothing has been counted in the car.
- The head unit going down with the phone still connected, and a phone call while CarPlay is at full height.
- Another phone. Everything was done with one iPhone on iOS 27.
- Removing version 1.0.0 from the car.
- Any other car.

### Known issues

- If the phone connected before Ridge was ready, unplug it and plug it in again. Ridge's page says so.
- Two short trips in a row can pause Ridge: if the car is switched off, and the head unit goes down, within a minute of Ridge starting or of the phone being plugged in, that counts as a failure. Touch "Start again" on its page.
- The first connection after an install is only counted. The map behind the wheel comes from the second.
- Unplugging the phone within twenty seconds of connecting, twice in a row and without Ridge having asked for it, turns the map behind the wheel off. Turn the switch on again.
- Eight of the ten languages were translated by machine and have not yet been read by someone who speaks them: Danish, German, Spanish, French, Italian, Dutch, Finnish and Swedish. English is one touch away, and a better word is a one-line change in `app/lang/`.
- When you remove Ridge in the car's Download Centre, the car may answer that it cannot be uninstalled. In our car it was gone after the car had been restarted. [Installing Ridge](docs/install.md#removing-ridge) has the steps.
- The port on the head unit for the driver display's picture is not closed to others yet. [Safety](docs/safety.md) says what that means.
- The phone sends sixty pictures a second, and the centre screen draws 20 to 40 of them.
- Touch is one finger at a time.
- By review, and not seen in the car: if the car repeats its word about the tile several seconds apart as Ridge is opened, Ridge's page can stay away. Make the tile small and large again.
- The screen Ridge shows while it works for a development stick with a plan on it is still in Norwegian. A stick with an empty `RIDGE` folder never brings it up.

## 0.10.0, a pre-release of 1.0.0

31 December 2026. The first version you can install yourself, and the first version of Ridge that needs no USB stick in the car. It is a pre-release: version 1.0.0 is to follow when this one has held up in ordinary driving, with a choice of language in the app.

| | |
|---|---|
| Package | `31667039RY.vbf`, 414,487 bytes |
| SHA-256 of the package | `a6f91ccab8a304421d9c877d7b296b1cc46b86ff04c1d7b421833ff5e9f9f172` |
| SHA-256 of the program inside | `5fc23ed7dd5f24255bbe97fde58c706d3df5ef819bbfa8b2910ac5f6e39af294` |
| Runs in | Volvo V90, model year 2020, Sensus Connect |

Read [Installing Ridge](docs/install.md) and [Safety](docs/safety.md) before you install it. Installing removes the car's Gracenote music database. Volvo's own free update is reported to put a database back. In our car it is not the one the car was delivered with.

### What it does

- **Starts by itself.** The car starts Ridge about a minute after the head unit has started. As far as we can tell, it does so when Ridge was the app you used last. No stick, and no touch.
- **CarPlay in full height, by itself.** When your phone connects, Ridge asks the car for its large view and shows the phone's picture there, 748 by 856 points.
- **Your phone's map in the driver display.** The Ridge mark fades in, stands for two seconds and gives way to the map.
- **A page of its own with two switches**, one for full height and one for the map behind the wheel.
- **A count of its own failures.** After two failures in a row, Ridge pauses, puts back what it changed and then changes nothing until you start it again.
- **Logs to a stick when you ask for them.** A stick with a folder named `RIDGE`, put in while Ridge is at work and its page is on the screen, gets the newest twenty logs. [Installing Ridge](docs/install.md) says why the stick must not be in the car when Ridge starts.

### How it was tried

At the desk: 1,317 tests on a PC, most of them against a made-up head unit. 88 rules of the new code were broken once on purpose, and a test noticed 86. The code was read by machine readers that had not written it: six times in one night, the first reading what the version before had left, the second everything that was new, each of the four after it the fixes that came out of the reading before. One more reading was made after the first day's drives.

In the car, on the first day:

- The car started Ridge by itself on three drives of three.
- Ridge asked for the large view nine times, and the car gave it nine times.
- The count of failed starts was nought at every start, and no part of Ridge ended on a fault.
- 49,260 pictures were decoded for the centre screen and 15,352 for the driver display, with no error.
- The car borrowed the screen five times, for a camera most likely, and CarPlay came back by itself each time.
- A stick brought out the logs of all ten starts.

That day was 26 minutes of running, on one car, with one phone. The longest CarPlay session was seven minutes.

### Seen and not understood

In the last ten minutes of that day CarPlay stopped by itself three times, and the car closed Ridge's page twice while the head unit stayed up: once three seconds after Ridge had asked for full height, once with no phone connected. Ridge was started again about 25 and 13 seconds later. The car's owner knows CarPlay stopping like this from before Ridge. We do not know why the car closed the page.

### Not tried in a car yet

- Turning the two switches off and on.
- The pause after two failures. Nothing has been counted.
- The head unit going down with the phone still connected. On the first day the phone's connection had ended before the head unit went down, all three times. Whether the cable came out first or the car was switched off first, the logs do not show.
- A phone call while CarPlay is in full height.
- Another phone. Everything was done with one iPhone on iOS 27.
- The fix for CarPlay not coming back after the car's chooser for drive modes. It is in, and it works against the made-up head unit.
- A long drive with this version. The parts that work with the phone ran eleven drives in the prototype before it, the longest 77 minutes.
- Removing this version from the car.
- Any other car.

### Known issues

- If the phone connected before Ridge was ready, take the cable out and put it in. Ridge's page says so. One drive of three.
- Two short trips in a row can pause Ridge: if the car is switched off, and the head unit goes down, within a minute of Ridge starting or of the phone being plugged in, that counts as a failure. Touch "Start igjen" on its page.
- The first connection after an install is only counted. The map behind the wheel comes from the second.
- Unplugging the phone within twenty seconds of connecting, twice in a row, turns the map behind the wheel off. Turn the switch on again.
- The port on the head unit for the driver display's picture is not closed to others yet. [Safety](docs/safety.md) says what that means.
- The app's own texts are in Norwegian. [Installing Ridge](docs/install.md) translates the ones you meet.
- The phone sends sixty pictures a second, and the centre screen draws 20 to 40 of them.
- Touch is one finger at a time.
- By review, and not seen in the car: if the car repeats its word about the tile several seconds apart as Ridge is opened, Ridge's page can stay away. Make the tile small and large again.
- Two small faults are known in the count of failures, found by a machine reader after the first day's drives. An ordinary drive does not reach either. [Safety](docs/safety.md) describes them.

## Before 0.10.0

Versions 0.1 to 0.9 were prototypes. They were steered from a plan on a USB stick, and none of them was released. [The timeline](docs/timeline.md) tells how they went.

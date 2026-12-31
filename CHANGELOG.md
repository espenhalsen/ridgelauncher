# Release notes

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

At the desk: 1,317 tests on a PC, most of them against a made-up head unit. 88 rules of the new code were broken once on purpose, and a test noticed 86. The code was read by reviewers who had not written it: six times in one night, the first reading what the version before had left, the second everything that was new, each of the four after it the fixes that came out of the reading before. One more reading was made after the first day's drives.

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
- Two small faults are known in the count of failures, found by a reviewer after the first day's drives. An ordinary drive does not reach either. [Safety](docs/safety.md) describes them.

## Before 0.10.0

Versions 0.1 to 0.9 were prototypes. They were steered from a plan on a USB stick, and none of them was released. [The timeline](docs/timeline.md) tells how they went.

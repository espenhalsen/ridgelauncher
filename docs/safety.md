# Safety

Ridge runs on the head unit of your car, so this page tells you exactly what it does there.

## What Ridge changes, and what it leaves alone

Ridge changes values in the memory of programs that are already running on the head unit. It does this to ask the phone for a larger picture, to receive a second picture for the driver display, and to show that picture where the car's map sits.

It writes nothing to the software stored in the car. Restart the head unit and every change is gone.

What stays in the car is the app itself, installed the way the head unit installs any app, and the app's own folder with its settings and logs.

## How it is built

- **It checks before it acts.** Ridge compares the car's programs with what it knows, piece by piece. Where something differs, it leaves that part alone and says so in its log.
- **It writes only what it can undo.** A value is changed only where Ridge finds exactly the value it expects, and each change is recorded.
- **It cleans up after itself.** When you unplug the phone, the changes are put back. If the app is stopped in the middle, the next start puts them back from the record.
- **It stays offline.** Ridge never connects to the internet. The one stream it receives is the picture for the driver display, sent by your phone over the cable.

One small piece of Ridge runs inside the car's own CarPlay program, because that is where the picture for the driver display arrives. A fault there would end the CarPlay session until the head unit starts it again. So this piece is kept small, it passes on everything it does not need, and it switches itself off as soon as something does not look the way it expects.

## How it is tested

- Every version runs against a made-up head unit on a PC before it reaches a car.
- The app's rules have tests, and we break each rule on purpose to see that a test notices. A handful of rules are held by review instead, and each of those is written down.
- In the car: a Volvo V90 from model year 2020. On two drives, the longest 77 minutes, both screens worked and everything was put back at the end.

## What is still ahead

- More cars. One model year and one software version are covered so far.
- More hours. The current version has been in the car since the end of December 2026.
- An independent review of the latest changes to the piece that runs inside the CarPlay program. It comes before the next release.

## Known issues

- Three times in 77 minutes the driver display showed the car's own map for about a tenth of a second before the phone's map came back.
- After the car's chooser for drive modes has been on the centre screen, the phone's picture does not always come back by itself.

## Your responsibility

Ridge is free software and comes with no warranty, as the licence says. It is an independent project, not made or endorsed by Volvo or Apple. Changing how the head unit of your car behaves may affect your warranty. You use Ridge at your own risk, and you are responsible for using the screens in your car in a way that is safe and legal where you drive.

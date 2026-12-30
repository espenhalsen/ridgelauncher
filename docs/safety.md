# Safety

Ridgelauncher runs on the head unit of a car. This page says plainly what it does there, what it does not do, what has been tested and what has not. Read all of it before you consider using the app.

## What Ridge changes

Ridge changes values in the memory of programs that are already running on the head unit. It does this to ask the phone for a larger picture, to receive a second picture for the driver display, and to show that picture where the car's map normally sits.

It writes nothing to the software stored in the car. When the head unit restarts, every change is gone.

What stays in the car is the app itself, installed the way the head unit installs any app, and the app's own folder with its settings and logs.

## What Ridge checks before it acts

- Before it changes anything, it compares the car's programs with what it knows, piece by piece. Where something differs, it leaves that part alone and says so in its log.
- It writes a value only where it finds exactly the value it expects, and it keeps a record of each change.
- When the phone is unplugged, the changes are put back. If the app is stopped in the middle, the next start puts them back from that record.

## The part that runs inside the car's CarPlay program

To reach the picture for the driver display, a small piece of Ridge has to run inside the car's own CarPlay program. A fault there would end the CarPlay session until the head unit starts it again. For that reason the piece is small, it passes on everything it does not need, and it switches itself off as soon as something does not look the way it expects.

## What has been tested

- The app's rules have tests, and we break each rule on purpose to see that a test notices. A handful of rules are held by review instead, and each of those is written down.
- The app runs against a made-up head unit on a PC before it reaches the car.
- In the car: a Volvo V90 from model year 2020, on two drives, the longest 77 minutes. Both screens worked on both drives, and everything was put back at the end of each.

## What has not been tested

- Any other car, model year or software version.
- Long daily use. The current version has been in the car since the end of December 2026.
- The latest changes to the piece that runs inside the CarPlay program have been reviewed by their author only. An independent review comes before any release.

## Known faults

- Three times in 77 minutes the driver display showed the car's own map for about a tenth of a second before the phone's map came back.
- After the car's chooser for drive modes has been on the centre screen, the phone's picture does not always come back by itself.

## Your own risk

Ridgelauncher comes with no warranty of any kind, as the licence says. It is not made, endorsed or supported by Volvo or Apple. Changing how the head unit of your car behaves may affect your warranty. If you use this software, you do so at your own risk, and you are responsible for using the screens in your car in a way that is safe and legal where you drive.

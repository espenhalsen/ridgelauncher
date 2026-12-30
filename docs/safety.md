# Safety

Ridge runs on the head unit of your car, so this page tells you exactly what it does there.

## What Ridge changes, and what it leaves alone

Ridge changes values in the memory of programs that are already running on the head unit, and in the registers of the display. It also places a small piece of its own in the car's program for the phone link. It does this to ask the phone for a larger picture, to receive a second picture for the driver display, and to show that picture where the car's map sits.

It writes nothing to the software or the settings stored in the car. Restart the head unit and every change is gone.

What stays in the car is the app itself, installed the way the head unit installs any app, and the app's own folder. That folder holds its settings, logs and records, and anything it has read from the car and not yet moved to the USB stick.

## How it is built

- **It checks before it acts.** Before Ridge changes anything in the car's phone program, it checks that the program is the build it knows. If it is not, Ridge writes nothing to it and says so in its log.
- **It looks before it writes.** Before changing a setting or a pointer, Ridge checks that it holds a value it knows. What would not put itself right is written down first.
- **It cleans up after itself.** After you unplug the phone, when its work for the drive ends, Ridge puts its changes back. The small piece it placed stays where it is, switched off, until the head unit restarts. If the app is stopped in the middle, restart the head unit and everything is as before.
- **It stays offline.** Ridge never connects to the internet. It asks your phone for the picture for the driver display and receives it on a local port that it opens for that.

## The piece inside the car's phone program

One small piece of Ridge runs inside the car's own program for the phone link, because that is where the picture for the driver display arrives. It is about ten kilobytes. It passes on what it does not need, leaves alone what it does not recognise, and switches itself off if setting up the second picture fails.

This is the part of Ridge that carries the most risk. A fault there could end the CarPlay session or restart the whole head unit. That is why it is the smallest part, the most tested, and the one that is read by reviewers who did not write it.

## How it is tested

- Every version runs against a made-up head unit on a PC before it reaches a car.
- The app's rules have tests, and we break each rule on purpose to see that a test notices. A handful of rules are held by review instead, and each of those is written down.
- The public pages are checked against the code by a reader who did not write it. This page is written from that reader's findings.
- In the car: a Volvo V90 from model year 2020. On two drives, the longest 77 minutes, both screens worked and everything was put back at the end.

## What is still ahead

- More cars. One model year and one software version are covered so far.
- More hours. The current version has been in the car since the end of December 2026.
- An independent review of the latest changes to the piece that runs inside the phone program. It comes before the next release.
- The local port for the second picture is opened by the car's own routine, and Ridge does not yet check who connects to it. Closing it to everything but the phone comes with the next version.

## Known issues

- Three times in 77 minutes the log shows the driver display handed back to the car's map for about a tenth of a second. The driver did not notice.
- After the car's chooser for drive modes has been on the centre screen, CarPlay does not come back by itself. Open the large view again.
- Touch is one finger at a time.

## Your responsibility

Ridge is free software and comes with no warranty, as the licence says. It is an independent project, not made or endorsed by Volvo or Apple. Changing how the head unit of your car behaves may affect your warranty. You use Ridge at your own risk, and you are responsible for using the screens in your car in a way that is safe and legal where you drive.

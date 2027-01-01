# Safety

Ridge runs on the head unit of your car, so this page tells you what it does there, what it leaves behind, and what has not been tried yet.

## What Ridge changes while it runs

Ridge changes values in the memory of programs that are already running on the head unit, and in the registers of the display. It also places a small piece of its own in the car's program for the phone link. It does this to ask the phone for a larger picture, to receive a second picture for the driver display, and to show that picture where the car's map sits.

None of that is written to the software or the settings stored in the car. When the head unit starts anew, every one of those changes is gone. About a minute later Ridge starts too, and does again what its switches say.

## What stays in the car

- **The app itself**: ten files in a folder of their own, put there by the install.
- **The app's own data folder**: its two settings, your choice of language, its records of what it has changed and of failed starts, and its logs, kept to the newest twenty and to eight megabytes. Ridge writes there at every start.
- **The install removes the car's Gracenote music database.** Ridge is installed through the door the car has for updates of that database, and as far as we can read the car's installer, an install of this kind deletes the database's folder first. Volvo's own free update is reported to put a database back. It is not the database our car was delivered with. [Installing Ridge](install.md) says what this means.
- **The car's own lists.** The car lists Ridge among its installed apps and in its list of parts, and its Gracenote entry carries the part number and letters of the Ridge package. The Download Centre looks for updates by itself. What it tells Volvo's servers about an app it does not know, we do not know.

Ridge is removed in the car's Download Centre, under the installed apps. When we removed the version before this one, the car answered that it could not be uninstalled, and it was gone after the car had been restarted. [Installing Ridge](install.md#removing-ridge) has the steps.

## How it is built

- **The build check.** Before Ridge changes anything in the car's phone program, it checks that the program is the build it knows. If it is not, Ridge writes nothing to it, and its page says "Ridge does not know this car".
- **Known values only.** Before changing a setting or a pointer, Ridge checks that it holds a value it knows or, for the two touch areas, numbers that can be an area of this screen. What would not put itself right is written down first.
- **Putting back.** When the phone leaves, Ridge points the driver display back at the car's map and hands the touch areas back. When you turn a switch off, it puts back what that switch changed: the map at once, full height when the phone has left. At every start it holds what the start before left on record against what is in the car, and puts back only what is still its own. The small piece it placed stays where it is, switched off, until the head unit starts anew.
- **The count of failures.** If the head unit goes down within a minute of Ridge starting or of a phone connecting, or if Ridge's own worker stops on a fault, that is counted. One drive without a failure clears the count. After two failures in a row Ridge pauses: it puts back what it changed, where a restart has not done so already, and then changes nothing until you tell it to start again. After four, it does not even show its page when the car starts it. A touch of its tile still does.
- **The two switches.** Full height and the map behind the wheel can each be turned off on Ridge's page. With both off, Ridge still starts with the car and shows its page, and it changes nothing.
- **No internet.** Ridge never makes a connection out. It asks your phone for the picture for the driver display and receives it on a port on the head unit that it has the car's own routine open.
- **Logs without your car's identity.** A USB stick with an empty folder named `RIDGE` gets Ridge's logs and nothing else. The report of the head unit, whose lists hold the car's VIN, is written only when you ask for it with a file of its own in that folder.

## The piece inside the car's phone program

One small piece of Ridge runs inside the car's own program for the phone link, because that is where the picture for the driver display arrives. It is about ten kilobytes. It lies in 1.7 megabytes of memory that Ridge sets aside in that program and that stay there until the head unit starts anew. It passes on what it does not need, leaves alone what it does not recognise, and switches itself off if setting up the second picture fails.

This is the part of Ridge that carries the most risk. A fault there could end the CarPlay session or restart the whole head unit. That is why it is the smallest part, has a test program of its own, and was read by machine readers that had not written it. It is untouched in this release: its bytes are the ones that ran on eleven drives in the prototype and in the release before this one.

## How it is tested

- Every version runs on a PC before it reaches a car. This release passed 1,406 tests there, most of them against a made-up head unit.
- The app's rules have tests, and we break each rule on purpose to see that a test notices. For this release sixty rules of the new code were broken so. A test noticed 59, and the build itself refuses the last. Two were not noticed at first, and the tests for them were made sharper. Some rules cannot be tried on a PC and are held by review instead, and each of those is written down.
- The code is read by independent machine readers that did not write it. [How the work is done](method.md) says what they are and what they are not. For this release there were four: one for the texts in all ten languages, one for the changes to the count of failures and to the stick, one for the page against the car's Qt, and one for the fixes that came out of the first three. The release before it was read seven times.
- Every page is drawn in each of the ten languages, at the car's width and narrower, with the car's own type, so that no text is cut and no letter is missing.
- The public pages are checked against the code by a machine reader that did not write them.
- In the car, a Volvo V90 from model year 2020. On the first day of the release before this one the car started Ridge by itself on three drives of three, Ridge asked the car for the full-height view nine times and got it nine times, and no part of Ridge ended on a fault. 49,260 pictures were decoded for the centre screen and 15,352 for the driver display without one error. The parts that work with the phone ran eleven drives in the prototype before that, the longest 77 minutes. Version 1.0.0 went into the same car on the day of its release, and the owner went through the whole app there: the chooser and several of its languages, CarPlay at full height and the map behind the wheel, both switches off and on, and the language kept over a restart of the car. Its logs are not read yet, so what is new in it is known from the car by that one trial.

## What is still ahead

- **More cars and phones.** One car, one model year, one software build, one driver display (12.3 inches) and one phone, an iPhone with iOS 27, so far. [Your car](install.md#your-car) says what Ridge does on a head unit it does not know, and how to tell us what it found.
- **Translations read by people.** Eight of the ten languages were translated by machine. A machine reader went through them and found one sentence with a wrong meaning in two languages, which was put right. Nobody who speaks the eight languages has read them yet. Ridge's texts tell you what to do, so a wrong word matters. English is one touch away.
- **The head unit going down with the phone still connected.** On the first day the phone's connection had ended before the head unit went down, all three times. Whether the cable came out first or the car was switched off first, the logs do not show. A phone call at full height is not tried either.
- **The open port.** Ridge has the car's own routine open the port for the second picture. Ridge does not yet check who connects to it, and we cannot show that it is closed to the head unit's other networks. Someone who reached it could switch the map behind the wheel off, which your switch turns on again, and make the head unit's decoder open for a size of their choosing. We found no way to run anything through it. Closing it needs new code inside the car's phone program, and that gets a review and a trial of its own first.
- **A way to connect anew by itself.** When the phone is already in the cable as the car starts, it can connect a second or two before Ridge is ready. Today you unplug it and plug it in again.

## Seen and not understood

In the last ten minutes of the first day with the release before this one, CarPlay stopped by itself three times, and the car closed Ridge's page twice while the head unit stayed up: once three seconds after Ridge had asked for full height, once with no phone connected. Ridge was started again about 25 and 13 seconds later, and it took up the phone again each time. The car's owner knows CarPlay stopping like this from before Ridge. We do not know why the car closed the page.

One thing from that day has a likely cause now. The logs held a rare warning from the car's Qt, and a machine reader found in Qt's own source a way it comes about: the page could be handed a new state while it was still taking the one before, and then showed the older one until something changed again. Ridge no longer does that. Whether the warning is gone from the car's own log has not been read yet.

## Known issues

- If the phone connected before Ridge was ready, CarPlay comes in the car's own window until the cable has been taken out and put in. Ridge's page says so.
- Two short trips in a row can pause Ridge: if the car is switched off, and the head unit goes down, within a minute of Ridge starting or of the phone being plugged in, that counts as a failure. Touch "Start again" on its page.
- The first phone connection after an install is only counted. The map behind the wheel comes from the second.
- A phone that is unplugged within twenty seconds of connecting counts against the map behind the wheel, unless Ridge's page had asked you to unplug it. Twice in a row, and Ridge turns that switch off. Turn it on again.
- When you remove Ridge, the car may answer that it cannot be uninstalled. In our car it was gone after a restart of the car.
- The phone sends sixty pictures a second, and the centre screen draws 20 to 40 of them, fewer while the driver display's picture is decoded as well.
- Touch is one finger at a time.
- By review, and not seen in the car: if the car repeats its word about the tile several seconds apart as Ridge is opened, Ridge's page can stay away. Make the tile small and large again.
- By review, and not seen in the car: if Ridge's page counts the second failure in the half second in which the car is closing it, what Ridge had changed stands until the head unit starts anew or "Start again" is touched.

## Your responsibility

Ridge is free software and comes with no warranty, as the licence says. It is an independent project, not made or endorsed by Volvo or Apple. Changing how the head unit of your car behaves may affect your warranty. You use Ridge at your own risk, and you are responsible for using the screens in your car in a way that is safe and legal where you drive.

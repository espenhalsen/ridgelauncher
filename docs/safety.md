# Safety

Ridge runs on the head unit of your car, so this page tells you plainly what it does there, what it leaves behind, and what has not been tried yet.

## What Ridge changes while it runs

Ridge changes values in the memory of programs that are already running on the head unit, and in the registers of the display. It also places a small piece of its own in the car's program for the phone link. It does this to ask the phone for a larger picture, to receive a second picture for the driver display, and to show that picture where the car's map sits.

None of that is written to the software or the settings stored in the car. When the head unit starts anew, every one of those changes is gone. About a minute later Ridge starts too, and does again what its switches say.

## What stays in the car

- **The app itself**: eight files in a folder of their own, put there by the install.
- **The app's own data folder**: its two settings, its records of what it has changed and of failed starts, and its logs, kept to the newest twenty and to eight megabytes. Ridge writes there at every start.
- **The install removes the car's Gracenote music database.** Ridge is installed through the door the car has for updates of that database, and as far as we can read the car's installer, an install of this kind deletes the database's folder first. Volvo's own free update is reported to put a database back. In our car it is not the one the car was delivered with. [Installing Ridge](install.md) says what this means.
- **The car's own lists.** The car lists Ridge among its installed apps and in its list of parts, and its Gracenote entry carries the part number and letters of the Ridge package. The Download Centre looks for updates by itself. What it tells Volvo's servers about an app it does not know, we do not know.

Earlier versions were removed in the car's Download Centre, under the installed apps. This version has not been removed yet.

## How it is built

- **The build check.** Before Ridge changes anything in the car's phone program, it checks that the program is the build it knows. If it is not, Ridge writes nothing to it. Its page is made to say so.
- **Known values only.** Before changing a setting or a pointer, Ridge checks that it holds a value it knows or, for the two touch areas, numbers that can be an area of this screen. What would not put itself right is written down first.
- **Putting back.** When the phone leaves, Ridge points the driver display back at the car's map and hands the touch areas back. When you turn a switch off, it puts back what that switch changed: the map at once, full height when the phone has left. At every start it holds what the start before left on record against what is in the car, and puts back only what is still its own. The small piece it placed stays where it is, switched off, until the head unit starts anew.
- **The count of failures.** If the head unit goes down within a minute of Ridge starting or of a phone connecting, or if Ridge's own worker stops on a fault, that is counted. One drive without a failure clears the count. After two failures in a row Ridge pauses: it puts back what it changed, where a restart has not done so already, and then changes nothing until you tell it to start again. After four, it does not even show its page when the car starts it. A touch of its tile still does.
- **The two switches.** Full height and the map behind the wheel can each be turned off on Ridge's page. With both off, Ridge still starts with the car and shows its page, and it changes nothing.
- **No internet.** Ridge never makes a connection out. It asks your phone for the picture for the driver display and receives it on a port on the head unit that it has the car's own routine open.

## The piece inside the car's phone program

One small piece of Ridge runs inside the car's own program for the phone link, because that is where the picture for the driver display arrives. It is about ten kilobytes. It lies in 1.7 megabytes of memory that Ridge sets aside in that program and that stay there until the head unit starts anew. It passes on what it does not need, leaves alone what it does not recognise, and switches itself off if setting up the second picture fails.

This is the part of Ridge that carries the most risk. A fault there could end the CarPlay session or restart the whole head unit. That is why it is the smallest part, has a test program of its own, and was read by reviewers who had not written it. It was left as it was in this release: its bytes are the ones that ran on eleven drives in the version before.

## How it is tested

- Every version runs on a PC before it reaches a car. This release passed 1,317 tests there, most of them against a made-up head unit.
- The app's rules have tests, and we break each rule on purpose to see that a test notices. For this release 88 rules of the new code were broken so, and a test noticed 86. Some rules cannot be tried on a PC and are held by review instead, and each of those is written down.
- The code was read six times in one night by reviewers who had not written it, the first reading what the version before had left, the second everything that was new, each of the four after it the fixes that came out of the reading before. Each round found something real. One more reading was made after the first day's drives. It found two small faults, which are listed under the known issues, and they stay in this pre-release: what we give out is the package that ran in the car.
- The public pages are checked against the code by a reader who did not write it.
- In the car, a Volvo V90 from model year 2020. On the first day with this release the car started Ridge by itself on three drives of three, Ridge asked the car for the full-height view nine times and got it nine times, and no part of Ridge ended on a fault. 49,260 pictures were decoded for the centre screen and 15,352 for the driver display without one error. The parts that work with the phone ran eleven drives in the version before, the longest 77 minutes.

## What is still ahead

- **More cars and phones.** One car, one model year, one software build, one driver display (12.3 inches) and one phone, an iPhone with iOS 27, so far.
- **More hours.** This release ran for 26 minutes on its first day, and the longest CarPlay session was seven minutes.
- **The switches and the pause in a car.** The two switches have only run in the on position in the car, and the count of failures has never had anything to count there. Both are tested on a PC.
- **The head unit going down with the phone still connected.** On the first day the phone's connection had ended before the head unit went down, all three times. Whether the cable came out first or the car was switched off first, the logs do not show. A phone call in full height is not tried either.
- **Removing this version.** Earlier versions did no work between phones. This one keeps a worker running.
- **The open port.** Ridge has the car's own routine open the port for the second picture. Ridge does not yet check who connects to it, and we cannot show that it is closed to the head unit's other networks. Someone who reached it could switch the map behind the wheel off, which your switch turns on again, and make the head unit's decoder open for a size of their choosing. We found no way to run anything through it. Closing it needs new code inside the car's phone program, and that gets a review and a trial of its own first.
- **A way to connect anew by itself.** When the phone is already in the cable as the car starts, it can connect a second or two before Ridge is ready.

## Seen and not understood

In the last ten minutes of the first day, CarPlay stopped by itself three times, and the car closed Ridge's page twice while the head unit stayed up: once three seconds after Ridge had asked for full height, once with no phone connected. Ridge was started again about 25 and 13 seconds later, and it took up the phone again each time. The car's owner knows CarPlay stopping like this from before Ridge. We do not know why the car closed the page.

## Known issues

- If the phone connected before Ridge was ready, CarPlay comes in the car's own window until the cable has been taken out and put in. Ridge's page says so. This happened on one drive of three.
- Two short trips in a row can pause Ridge: if the car is switched off, and the head unit goes down, within a minute of Ridge starting or of the phone being plugged in, that counts as a failure. Touch "Start igjen" on its page.
- The first phone connection after an install is only counted. The map behind the wheel comes from the second.
- A phone that is unplugged within twenty seconds of connecting counts against the map behind the wheel. Twice in a row, and Ridge turns that switch off. Turn it on again.
- The phone sends sixty pictures a second, and the centre screen draws 20 to 40 of them, fewer while the driver display's picture is decoded as well.
- Touch is one finger at a time.
- The app's own texts are in Norwegian.
- Two small faults are known in the count of failures. An ordinary drive does not reach either. In a Ridge that has already paused, one more failure can be counted that never happened. And if a stick is pulled out while Ridge is moving its logs onto it, and that move does not finish, one failure can be counted half a minute later. Both are to be mended in the next version.
- By review, and not seen in the car: if the car repeats its word about the tile several seconds apart as Ridge is opened, Ridge's page can stay away. Make the tile small and large again.

## Your responsibility

Ridge is free software and comes with no warranty, as the licence says. It is an independent project, not made or endorsed by Volvo or Apple. Changing how the head unit of your car behaves may affect your warranty. You use Ridge at your own risk, and you are responsible for using the screens in your car in a way that is safe and legal where you drive.

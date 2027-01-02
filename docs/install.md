# Installing Ridge

This page takes you from a release file to CarPlay at full height. Read it through once before you go to the car. The install itself takes a few minutes.

Read [Safety](safety.md) as well. It says what Ridge changes in the car and what it leaves behind.

## Your car

Ridge 1.0.0 is developed and tested on one car:

| | |
|---|---|
| Car | Volvo V90, model year 2020 |
| Head unit | Sensus Connect. Volvo's support pages list 90-series cars built from week 17 of 2018 as IHU 3.2 |
| Head unit hardware | Part 32141085 AA, as the unit itself reports it |
| Car software | 5.1.17, as the Volvo Cars app shows it |
| Driver display | 12.3 inches |
| Phone | iPhone with iOS 27, on a cable |

You do not need to find out what your own car has. Ridge does that for you. Before it changes anything in the car's phone program, it checks that the program is the exact build it knows. The check is on the head unit's software and not on the model, so a Volvo with the same head unit and the same software should pass it, whatever the model. On any other build Ridge changes nothing there. We do not know whether the number in the Volvo Cars app tells the head unit's software apart. Ridge's own check is what tells.

Finding out is not free: the install removes the car's Gracenote music database whether Ridge then knows your car or not. The next section says what that means.

One owner tried on the first day: an XC90 from model year 2016 took the package, and Ridge is not compatible there, in the owner's words. Volvo's support pages list 90-series cars built from week 17 of 2018 as the generation of head unit that ours has, so a car from 2016 most likely has an earlier one. If your car is that old, expect the same until someone reports otherwise.

After the install, Ridge's page tells you which it was:

| What you see | What it means | What we would like from you |
|---|---|---|
| "Connect your phone", and CarPlay opens at full height when you plug in | Your head unit has the software Ridge knows | The model, the model year and your driver display. You may be the first with that car |
| CarPlay opens at full height, and the map never comes behind the wheel | The part for the driver display did not find what it knows, or your driver display is another one | The same, and the logs (see "Sending us the logs" below) |
| "Ridge does not know this car" | Your head unit has other software. Ridge has changed nothing in the car's programs | The same, and the logs. They tell us which build Ridge met |
| The page goes on saying "Connect your phone", and CarPlay stays in the car's own window | The car's phone program was not found, or could not be read | The same, and the logs |
| The tile only shows a loading sign, at the first touch and at every touch after it | Most likely Ridge's test of itself at its first start did not hold, or its page could not be drawn. Either way Ridge does nothing | Tell us, and remove Ridge (see "Removing Ridge"). If you will, bring the logs out first, by the second way under "Sending us the logs" |

Open an issue in this repository and tell us what you saw. A report from a car that works is as useful as one from a car Ridge does not know: each one tells us where Ridge stands.

Three owners have reported since the release. In an S60 T6 from model year 2020 and a V60 T6 Recharge from model year 2022 (system version 5.1.17, as its owner gives it) Ridge works, with the phone's map behind the wheel; the owner of the V60 tells of CarPlay at full height as well. The third is the XC90 from 2016 named above. All three cars took the package. These are the owners' own reports, and we have not seen the logs of those cars. So of the three things below, the first is answered for those three cars and the third went well in two of them:

- Whether another car accepts the package at all. The car takes Ridge in as an update of its Gracenote music database, under the part number of Volvo's own Gracenote update for our car. If Volvo's update for your market has another part number, [Building Ridge yourself](building.md) shows how to label a package to match it.
- How the check behaves in a real car with another build. It is tested on a PC against a made-up head unit.
- What Ridge's first start does in another car. Before it shows its page it tests, once, that a fault of its own ends Ridge and nothing else, by starting a copy of itself that faults on purpose. And it draws its page with the car's own Qt. Both have run in one car. An early version of ours, which drew in another way, restarted our head unit the moment it was opened.

The check does not look at the driver display. The map behind the wheel has been seen with the 12.3-inch display only.

## What installing changes, and what it costs you

What Ridge changes in the car's own programs while it runs is in memory, and is gone when the head unit starts anew. On the car's storage it writes only its own data folder: its settings, your choice of language, its records and its logs. Installing is different. It is the one step that changes something of the car's own there:

- **Ridge's own files**, ten of them, in a folder of their own.
- **The car's Gracenote music database is removed.** Ridge comes in through the door the car has for updates of that database. As far as we can read the car's installer, it deletes the database's folder in an install of this kind, and Ridge puts nothing in its place. After our installs the database was no longer in our car, and the day after the first one the car twice showed a message about a Gracenote error when Bluetooth was opened. Music information that the car looks up in that database is gone.
- **The car's entry for its Gracenote part** becomes the part number and letters of the Ridge package, 31667039 SA for this release, as it did after our earlier installs.
- **The car lists Ridge** among its installed apps and in its own list of parts.

What you can put in the database's place is Volvo's own Gracenote update, a free download of about 2.8 gigabytes from Volvo's support pages for your market. It is a database from 2017. Our car was delivered with another one, which we have not found for download, so what comes back is a Gracenote database and not the one the car had. A user of another app that installs the same way reports that Volvo's update cleared the error. We have not tried it ourselves, and with it whether the car takes Volvo's letters after Ridge's. If you install it, do so after Ridge and not before: as far as we can tell, each install through this door removes the database again.

## What you need

- The release file `31667039SA.vbf` from this repository's [releases page](../../../releases), or the zip beside it, which holds the same file in the two places we put it.
- A USB stick formatted as FAT32, with no other package file on it. Keep Volvo's Gracenote update on another stick.
- An iPhone and its cable.

Check the file before you use it. Its SHA-256 is

```
40e9cb3cbeb0c2d0d6b1ddd2dcb64a15867912c12ab5e53ed6d34f79349206dc
```

On Windows: `certutil -hashfile 31667039SA.vbf SHA256`.

## Prepare the stick

Put the file in two places on the stick:

```
31667039SA.vbf
Sensus Update SPA (Sensus Update SPA (Gracenote))\31667039SA.vbf
```

Keep the file's name and both places as they are. The name is formed the way Volvo's own file is named, and the folder is the one Volvo's own download program makes. Every install of ours was made so, and we have not tried anything else. The zip unpacks to this layout.

Eject the stick properly before you pull it out, so that the whole file is on it.

**If you prepare the stick on a Mac**, the car may answer that a newer version is already installed, and install nothing. Two owners met this on the first day after the release. A Mac puts hidden files on the stick beside the package, with names that begin with `._`, and by their account the car tries to read one of those. We have not tried a Mac ourselves. One of the two formatted the stick anew, copied the files from a Windows PC, and the install went through. A user who knows the same thing from another app cleans the stick on the Mac instead, before ejecting it:

```
dot_clean -m /Volumes/YOUR_STICK
```

with the stick's own name in place of `YOUR_STICK`. We have not seen that way confirmed yet.

## Coming from version 0.10.0

Take 0.10.0 out of the car before you put 1.0.0 in. Two versions in the car at once would both try to steer the car's phone program.

1. Open Ridge 0.10.0 and turn both of its switches off ("Av"). Leave the phone's cable out, and keep the stick with 1.0.0 out of the car until 0.10.0 is gone.
2. Open the car's Download Centre, go to the installed apps, and touch the uninstall button beside Ridge. **Our car answered that Ridge could not be uninstalled.**
3. Switch the car off and open the door. The centre screen goes dark. Close the door and start the car again. **In our car Ridge was gone after that, by itself, and no tile was left in the app view.**
4. If it is still there in yours, touch the uninstall button once more within the first minute after the start. After about a minute the car starts Ridge by itself. We have not needed this step, so it is untried.
5. See that no tile named Ridge is left in the app view. Then install 1.0.0 as below.

If 0.10.0 will not go, install nothing. Turn its two switches on again, drive as before, and tell us.

We think the car cannot remove a program while it is running, and finishes the removal when the head unit starts anew. That is our reading of one removal, not something we have shown. If you mean to send us logs of 0.10.0, bring them out before you remove it: we do not know what the removal leaves of them.

Your settings do not come along. Version 1.0.0 starts with both switches on, in English.

## Install

This is how we do it:

1. Switch the ignition on, or start the car. Leave the phone's cable out.
2. Put the stick in.
3. The centre screen asks whether you want to update the Gracenote database. In our car, in Norwegian: "Vil du oppdatere Gracenote®-database?" Answer yes.
4. Wait until a band at the top says that the Gracenote data is installed. It comes within about a minute.
5. Take the stick out. Ridge does not need it again.
6. Switch the car off and open the door. The centre screen goes dark.
7. Close the door, start the car again and open the app view. After a couple of seconds the tile named **Ridge** appears there.

If the tile does not appear, move a tile in the app view. At our very first install, before we knew the steps above, the tile showed up after that.

If the car says the data is already installed, it has these letters on record from an earlier install of the same package, and nothing was written.

If the car says that it could not read the file and that a newer version is already installed, Ridge is not installed. Our car said exactly that once, to a package of ours with a fault in it, and no tile came. With the release file there are three likely reasons. The first is a stick prepared on a Mac: see "Prepare the stick" above. The second costs nothing to rule out: the file is not whole on the stick, so check its sum on the stick itself. The third: as far as we know from others who install apps through this door, the car answers so when it has letters on record that come after this package's, from another such app. [Building Ridge yourself](building.md) shows how to make the package with letters of your own.

## First start: choose your language

Make the first start and the first two connections with the car standing still. In a car other than ours it is the first time Ridge runs there.

1. Touch **Ridge**. The first time takes a few seconds longer. Its page is in English and says "Connect your phone".
2. At the foot of the page, on the left, is a button with a flag and the letters "EN". Touch it. A list of ten languages opens upward.
3. Touch your language. Every text changes at once, the two lines on Ridge's tile with them, and Ridge keeps your choice for every drive after this.

A touch beside the list closes it and changes nothing.

<p align="center">
  <img src="img/language-list.png" alt="Ridge's first page with the list of ten languages open" width="70%">
</p>

*The list of languages, drawn on a PC from the app's own page files. In the car the letters are the car's own.*

English and Norwegian were written for Ridge. Danish, German, Spanish, French, Italian, Dutch, Finnish and Swedish were translated by machine and have not yet been read by someone who speaks them. If a sentence is wrong or odd in your language, tell us in an issue: each language is one text file, and a correction is one line. This page quotes Ridge's texts in English.

## The first two connections

1. Leave Ridge as the large tile on the home view, and plug in your phone. CarPlay opens at full height by itself.
2. Leave the phone in for half a minute. The first connection after an install is only counted for the driver display, and Ridge's page says so: "The map behind the wheel comes from the second time you connect."
3. Take the cable out and put it in again. CarPlay opens at full height again. In the driver display the Ridge mark fades in, stands for two seconds and gives way to your phone's map.

For the map behind the wheel, the car's own setting for a map in the driver display has to be on. Ridge draws where that map sits.

## Every drive after that

The car starts Ridge again by itself, about a minute after the head unit has started. On the first day of the version before this one it did so on three drives of three, each time as the large tile. As far as we can tell, the car starts the app that was used last. So leave Ridge as the large tile when you leave the car, and plug in your phone when you are ready. Ridge asks for full height only while its tile is the large one.

- **If Ridge does not come up**, or comes up behind another tile, touch its tile once.
- **If the phone was already in the cable when you started the car**, it may have connected before Ridge was ready. CarPlay then comes in the car's own small window, and Ridge's page says "Unplug and replug the cable". Do that, and full height opens.
- **If you leave CarPlay with the home button**, Ridge does not open full height again by itself, or you would never get out. Open the Ridge tile and touch "Open CarPlay".

The reversing camera takes the screen when it needs it, and CarPlay comes back by itself within a few seconds after the car is done.

## Ridge's page

<p align="center">
  <img src="img/first-page.png" alt="Ridge's first page in English: Connect your phone" width="70%">
</p>

*Ridge's first page, drawn on a PC from the app's own page files. At your first start the sentence under the heading is another one: it says that the map comes from the second time you connect.*

The button with the flag opens the list of languages. "Settings" has two switches, each with "Off" and "On":

| Switch | What it does |
|---|---|
| Full screen | CarPlay at full height on the centre screen |
| Map behind the wheel | Your phone's map in the driver display |

A change applies from the next time the phone connects. Turning the map off gives the driver display back to the car at once. "About Ridge" shows the version.

## When something is not right

| The page says | What it means | What you do |
|---|---|---|
| "Unplug and replug the cable" | The phone connected before Ridge was ready | Take the cable out and put it in. Doing so is not held against the map behind the wheel |
| "Ridge is paused" | Two failures in a row were counted: the head unit went down within a minute of Ridge starting or of the phone connecting, or Ridge's own worker stopped. Ridge puts back what it changed, where the head unit's restart has not done so already, and then touches nothing | If you know it was you, for example the car switched off right after the phone was plugged in, touch "Start again". If it came by itself, leave it paused and tell us |
| "Map behind the wheel" is off, with "Switched off by Ridge. Turn on to try again." | The phone left within twenty seconds of connecting, twice in a row, or the piece in the car's phone program switched itself off | Turn the switch on again |
| "Ridge waits until the next drive" | Something in the car was not as Ridge knows it, and it does no more on this drive | Nothing. Tell us if you see it |
| "Ridge does not know this car" | The car's software is another build than the one Ridge is made for. Ridge has changed nothing in the car's programs | Tell us the model and the model year, and send the logs |
| "The USB stick is in" | A stick with a folder named `RIDGE` is in the car. Ridge starts again when it has been taken out | Take the stick out |

Two short trips in a row can pause Ridge without anything being wrong: if the car is switched off, and the head unit goes down, within a minute of Ridge starting or of the phone being plugged in, that counts as a failure. "Start again" puts it right.

If a picture in the driver display looks wrong and stays, take the cable out. If that does not help, turn "Map behind the wheel" off.

A restart of the head unit undoes everything Ridge changed in memory. This car has no button for that: holding the home button only turns the screen off. When the car is switched off and the door is opened, the centre screen goes dark, and in our car the head unit has started anew at every start of the car after that. About a minute after it has started, Ridge starts too, and does again what its switches say.

To have Ridge leave the car's programs alone without removing it, turn both switches off. It still starts with the car and shows its page, and it changes nothing.

## Sending us the logs

Ridge keeps a log of each start in its own folder in the car: the newest twenty logs, which is ten drives or fewer, and eight megabytes at most. To bring them out:

1. Make a folder named `RIDGE` on a USB stick, and put nothing in it.
2. Wait until Ridge's page is on the screen. Then, with the phone's cable out, put the stick in and wait half a minute. The page says "The USB stick is in".
3. Take the stick out. The logs are in `RIDGE\out`, in folders under `held`. If folders are missing, they are still in the car: put the stick in once more.

**From version 1.0.0 a stick like this gets the logs and nothing else.** Ridge can also write a report of the head unit, with lists of its registry and files. In our own such reports those lists hold the car's VIN and the phone's Bluetooth address. Ridge writes them only when the folder `RIDGE` holds a file named `unit.txt`, so leave the folder empty. This is tried on a PC and has not yet been read back from a car, so look for yourself: **send us only the folders under `held`. If the stick holds a file named `report.txt`, `registry.txt`, `tree.txt` or `windows.txt`, do not send it, and tell us.** An issue in this repository is public.

The way above needs Ridge at work. A Ridge that is paused, or that started with both switches off, has no worker to move the logs. There is a second way: switch the car off, open the door until the centre screen is dark, and start the car with the stick in. When Ridge starts, about a minute after the head unit if it was the app you used last, or at a touch of its tile, that start moves the logs, shows no page and does nothing else. Wait a minute more, take the stick out, and touch Ridge's tile. This second way is tested on a PC and has not been done in a car.

The logs are plain text, so read them before you send them. They hold times, which tell when you drove, and what Ridge and the car's phone program did. In our own we have found neither the car's identity nor the phone's name.

## Removing Ridge

1. Turn both switches off. Leave the phone's cable out.
2. Open the car's Download Centre, go to the installed apps, and touch the uninstall button beside Ridge. The car may answer that Ridge cannot be uninstalled. Ours did, with the version before this one.
3. Switch the car off and open the door, so that the centre screen goes dark. Close the door and start the car again. In our car Ridge was gone after that, by itself, and no tile was left in the app view.
4. If it is still listed, touch the uninstall button once more within the first minute after the start. After about a minute the car starts Ridge by itself. We have not needed this step, so it is untried.

With both switches off, Ridge has nothing of its own at work in the car's phone program, and a new start of the head unit clears the rest. We think the car cannot remove a program while it is running, and finishes when the head unit starts anew. That is our reading of one removal, of the version before this one. Version 1.0.0 itself has not been removed from a car yet.

If you mean to send us logs, bring them out before you remove Ridge. After the removal of our first two versions, the car had deleted their folders and their entries in its list of parts. It kept two small folders where the database was, and its Gracenote entry still carried our letters. What the removal of the version before this one left, we have not looked at. So we expect the car to answer "already installed" to the same release file after a removal, until another Gracenote package has been installed.

Removing Ridge does not bring the Gracenote database back. For that, see above.

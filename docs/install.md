# Installing Ridge

This page takes you from a release file to CarPlay in full height. Read it through once before you go to the car. The install itself takes a few minutes.

Ridge is new. Version 0.10.0 is a pre-release: it has run in one car, for one day, with one phone. Read [Safety](safety.md) first, and decide for yourself.

## Is your car one Ridge knows?

Ridge 0.10.0 runs in a Volvo V90 from model year 2020 with Sensus Connect. It is written for the exact build of the head unit's software that this car has, and it has been used with one phone, an iPhone with iOS 27. Our car has the 12.3-inch driver display. The check below does not look at the driver display, and the map behind the wheel has not been seen in any other.

You do not need to find out your build yourself. Before Ridge changes anything in the car's phone program, it checks that the program is the build it knows. On any other build it changes nothing there. Its page should then say "Ridge kjenner ikke bilen" (Ridge does not know this car). If the car's phone program is not found, or cannot be read, the page goes on saying "Koble til telefonen" (connect the phone), and CarPlay stays in the car's own window.

Three things are not known yet, because there is no second car:

- Whether another car accepts the package at all. The car takes Ridge in as an update of its Gracenote music database, under the part number of Volvo's own Gracenote update for our car.
- How the check behaves in a real car with another build. It is tested on a PC against a made-up head unit.
- What Ridge's first start does in another car. Before it shows its page it tests, once, that a fault of its own ends Ridge and nothing else, by starting a copy of itself that faults on purpose. And it draws its page with the car's own Qt. Both have run in one car. If the tile only shows a loading sign, at the first touch and at every touch after it, that test did not hold, and Ridge does nothing from then on. An early version of ours, which drew in another way, restarted our head unit the moment it was opened.

If your car is the second, tell us how it went in an issue: the model, the model year and what Ridge's page said.

## What installing changes, and what it costs you

What Ridge changes in the car's own programs while it runs is in memory, and is gone when the head unit starts anew. On the car's storage it writes only its own data folder: its settings, its records and its logs. Installing is different. It is the one step that changes something of the car's own there:

- **Ridge's own files**, eight of them, in a folder of their own.
- **The car's Gracenote music database is removed.** Ridge comes in through the door the car has for updates of that database. As far as we can read the car's installer, it deletes the database's folder in an install of this kind, and Ridge puts nothing in its place. After our installs the database was no longer in our car, and the day after the first one the car twice showed a message about a Gracenote error when Bluetooth was opened. Music information that the car looks up in that database is gone.
- **The car's entry for its Gracenote part** becomes the part number and letters of the Ridge package, 31667039 RY for this release, as it did after our earlier installs.
- **The car lists Ridge** among its installed apps and in its own list of parts.

What you can put in the database's place is Volvo's own Gracenote update, a free download of about 2.8 gigabytes from Volvo's support pages for your market. It is a database from 2017. Our car was delivered with another one, which we have not found for download, so what comes back is a Gracenote database and not the one the car had. A user of another app that installs the same way reports that Volvo's update cleared the error. We have not tried it ourselves, and with it whether the car takes Volvo's letters after Ridge's. If you install it, do so after Ridge and not before: as far as we can tell, each install through this door removes the database again.

## What you need

- The release file `31667039RY.vbf` from this repository's [releases page](../../../releases), or the zip beside it, which holds the same file in the two places we put it.
- A USB stick formatted as FAT32, with no other package file on it. Keep Volvo's Gracenote update on another stick.
- An iPhone and its cable.

Check the file before you use it. Its SHA-256 is

```
a6f91ccab8a304421d9c877d7b296b1cc46b86ff04c1d7b421833ff5e9f9f172
```

On Windows: `certutil -hashfile 31667039RY.vbf SHA256`.

## Prepare the stick

Put the file in two places on the stick:

```
31667039RY.vbf
Sensus Update SPA (Sensus Update SPA (Gracenote))\31667039RY.vbf
```

Keep the file's name and both places as they are. The name is formed the way Volvo's own file is named, and the folder is the one Volvo's own download program makes. Every install of ours was made so, and we have not tried anything else. The zip unpacks to this layout.

Eject the stick properly before you pull it out, so that the whole file is on it.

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

## First drive

Ridge's own texts are in Norwegian in this version. Version 1.0.0 is to have a choice between English and Norwegian. The texts you will meet are translated below.

1. Touch **Ridge**. Its page says "Koble til telefonen" (connect the phone).
2. Leave Ridge as the large tile on the home view, and plug in your phone. CarPlay opens in full height by itself.
3. Leave the phone in for half a minute. The first connection after an install is only counted for the driver display.
4. Take the cable out and put it in again. CarPlay opens in full height again. In the driver display the Ridge mark fades in, stands for two seconds and gives way to your phone's map.

For the map behind the wheel, the car's own setting for a map in the driver display has to be on. Ridge draws where that map sits.

## Every drive after that

The car starts Ridge again by itself, about a minute after the head unit has started. On our first day it did so on three drives of three, each time as the large tile. As far as we can tell, the car starts the app that was used last. So leave Ridge as the large tile when you leave the car, and plug in your phone when you are ready. Ridge asks for full height only while its tile is the large one.

- **If Ridge does not come up**, or comes up behind another tile, touch its tile once.
- **If the phone was already in the cable when you started the car**, it may have connected before Ridge was ready. CarPlay then comes in the car's own small window, and Ridge's page says "Ta kabelen ut og inn" (take the cable out and put it in). Do that, and full height opens. On our first day this happened on one drive of three.
- **If you leave CarPlay with the home button**, Ridge does not open full height again by itself, or you would never get out. Open the Ridge tile and touch "Åpne CarPlay" (open CarPlay).

The reversing camera takes the screen when it needs it, and CarPlay comes back by itself about three seconds after the car is done.

## Ridge's page

The page has two switches under "Innstillinger" (settings), each with "Av" (off) and "På" (on):

| Switch | What it does |
|---|---|
| Fullskjerm | CarPlay in full height on the centre screen |
| Kart bak rattet | Your phone's map in the driver display |

A change applies from the next time the phone is plugged in. Turning the map off gives the driver display back to the car at once. "Om Ridge" (about Ridge) shows the version.

Both switches have run in the car in the on position only. Turning them off and on is tested on a PC.

## When something is not right

| The page says | What it means | What you do |
|---|---|---|
| "Ta kabelen ut og inn" | The phone connected before Ridge was ready | Take the cable out and put it in |
| "Ridge er satt på pause" (Ridge is paused) | Two failures in a row were counted: the head unit went down within a minute of Ridge starting or of the phone connecting, or Ridge's own worker stopped. Ridge puts back what it changed, where the head unit's restart has not done so already, and then touches nothing | If you know it was you, for example the car switched off right after the phone was plugged in, touch "Start igjen" (start again). If it came by itself, leave it paused and tell us |
| "Kart bak rattet" is off, with "Slått av av Ridge" (switched off by Ridge) | The phone left within twenty seconds of connecting, twice in a row, or the piece in the car's phone program switched itself off | Turn the switch on again |
| "Ridge venter til neste tur" (Ridge waits until the next drive) | Something in the car was not as Ridge knows it, and it does no more on this drive | Nothing. Tell us if you see it |
| "Ridge kjenner ikke bilen" | The car's software is another build than the one Ridge is made for. Nothing is changed | Tell us the model and the model year |

Two short trips in a row can pause Ridge without anything being wrong: if the car is switched off, and the head unit goes down, within a minute of Ridge starting or of the phone being plugged in, that counts as a failure. "Start igjen" puts it right. While paused, the page also says "Bilen er som fra fabrikken" (the car is as from the factory). That is said of what Ridge changes while it runs, which Ridge has put back or a new start of the head unit has cleared. Its small piece stays in the phone program, switched off, until that start. It is not true of the Gracenote database.

If a picture in the driver display looks wrong and stays, take the cable out. If that does not help, turn "Kart bak rattet" off.

A restart of the head unit undoes everything Ridge changed in memory. This car has no button for that: holding the home button only turns the screen off. When the car is switched off and the door is opened, the centre screen goes dark, and on our first day the head unit had started anew at every start of the car after that. About a minute after it has started, Ridge starts too, and does again what its switches say.

To have Ridge leave the car's programs alone without removing it, turn both switches off. It still starts with the car and shows its page, and it changes nothing.

## Sending us the logs

Ridge keeps a log of each start in its own folder in the car: the newest twenty logs, which is ten drives or fewer, and eight megabytes at most. To bring them out:

1. Make a folder named `RIDGE` on a USB stick.
2. Wait until Ridge's page is on the screen. Then, with the phone's cable out, put the stick in and wait half a minute. The page says "Minnepinnen står i" (the stick is in).
3. Take the stick out. The logs are in `RIDGE\out`, in folders under `held`. If folders are missing, they are still in the car: put the stick in once more.

This works while Ridge is at work. A Ridge that is paused, or that started with both switches off, moves nothing, and its page goes on saying what it said. From a paused Ridge the logs come out in one of two ways. Leave the stick in while the car starts Ridge once more: Ridge then shows no page, moves its logs, and writes the four report files named below. Or touch "Start igjen" and then do as above: Ridge works again, and its logs still hold the starts that led to the pause. We have not done the first with a stick that holds nothing but the folder.

**Put that stick in only while Ridge's page is on the screen, and take it out again.** A stick with a `RIDGE` folder is how Ridge is steered during development. If it is in the car when Ridge starts, at the start of a drive or at a touch of its tile, Ridge shows no page and gives no full height until the stick is out and its tile is touched again, and it writes a report of the head unit to the stick: `report.txt`, `registry.txt`, `tree.txt` and `windows.txt`. In our own such reports, `registry.txt` and `tree.txt` hold the car's VIN, and `tree.txt` the phone's Bluetooth address.

**Send us only the folders under `held`. Look for those four files every time, and delete them with everything else that is not under `held`.** On our first day the car closed Ridge's page twice and it was started again within half a minute, and a start while the stick is in writes them. The logs are plain text, so read them before you send them. They hold times, which tell when you drove, and what Ridge and the car's phone program did. In our own we have found neither the car's identity nor the phone's name.

## Removing Ridge

1. Turn both switches off and end the drive.
2. At the next drive, before you plug in the phone, open the car's Download Centre, go to the installed apps, and touch the uninstall button beside Ridge.

With both switches off at its start, Ridge has no worker running and nothing of its own in the car's phone program. That order follows from the program's code. Every earlier version was removed from our car in the Download Centre. This version has not been removed yet.

After the removal of our first two versions, the car had deleted their folders and their entries in its list of parts. It kept two small folders where the database was, and its Gracenote entry still carried our letters. So we expect the car to answer "already installed" to the same release file after a removal, until another Gracenote package has been installed.

Removing Ridge does not bring the Gracenote database back. For that, see above.

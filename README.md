<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="design/brand/ridge-mark-white.svg">
    <img src="design/brand/ridge-mark-black.svg" width="84" height="84" alt="The Ridge mark">
  </picture>
</p>

<h1 align="center">Ridgelauncher</h1>

<p align="center">
  Full-screen Apple CarPlay on the centre screen of your Volvo,<br>
  and your phone's map in the driver display.
</p>

<p align="center">
  <img src="docs/img/badge-status.svg" alt="Release: 1.0.0" height="22">
  <img src="docs/img/badge-car.svg" alt="Tested on: Volvo V90, model year 2020" height="22">
  <img src="docs/img/badge-unit.svg" alt="Head unit: Sensus Connect, IHU 3.2" height="22">
  <img src="docs/img/badge-languages.svg" alt="Languages: 10" height="22">
  <img src="docs/img/badge-licence.svg" alt="Licence: GPL-3.0-or-later" height="22">
</p>

<p align="center">
  <a href="docs/install.md">Install</a> ·
  <a href="docs/safety.md">Safety</a> ·
  <a href="docs/how-it-works.md">How it works</a> ·
  <a href="docs/building.md">Build it yourself</a> ·
  <a href="docs/timeline.md">Timeline</a> ·
  <a href="docs/method.md">How the work is done</a>
</p>

<p align="center">
  <img src="docs/img/guidance-1.jpg" alt="The phone's guidance in the driver display of a Volvo V90" width="100%">
</p>

Ridgelauncher, or Ridge for short, is an open-source app for Volvo cars with Sensus Connect. It gives CarPlay the full height of the centre screen and puts your phone's own navigation view where the car's map sits in the driver display. You install it once from a USB stick. After that the car starts it by itself when it was the app you used last, in the language you choose. It is developed by Halsen Utvikling and released under the GNU General Public License, version 3 or later.

Ridge is an independent project. It is not made or endorsed by Volvo or Apple.

## What you get

- **CarPlay at full height.** The picture runs from the car's top bar down to the climate row, and you tap and swipe in it as usual, with one finger.
- **Your phone's map in the driver display.** The map and turn-by-turn guidance from your phone, right behind the wheel.
- **Install once.** The car starts Ridge by itself. When your phone connects after Ridge is up, CarPlay opens at full height without a touch.
- **Ten languages.** A flag on Ridge's page opens the list: English, Dansk, Deutsch, Español, Français, Italiano, Nederlands, Norsk, Suomi and Svenska. Ridge remembers your choice.
- **The reversing camera.** It still takes the screen when it needs it, and CarPlay returns by itself afterwards.
- **Two switches.** Full height and the map behind the wheel can each be turned off on Ridge's own page.

<p align="center">
  <img src="docs/img/both-screens-2.jpg" alt="Both screens at once: the phone's map behind the wheel and CarPlay at full height on the centre screen" width="100%">
</p>

## Tested on

Version 1.0.0 is developed and tested on this car:

| | |
|---|---|
| Car | Volvo V90, model year 2020 |
| Head unit | Sensus Connect. Volvo's support pages list cars of this model and age as IHU 3.2 |
| Head unit hardware | Part 32141085 AA, as the unit itself reports it |
| Car software | 5.1.17, as the Volvo Cars app shows it |
| Driver display | 12.3 inches |
| Phone | iPhone with iOS 27, on a cable |

Ridge looks at the software in the head unit, not at the model name on the car. Before it changes anything in the car's phone program, it checks that the program is the exact build it knows. A Volvo with the same head unit and the same software should pass that check, whatever the model. On any other build Ridge changes nothing there, and its page says so. We do not know whether the number in the Volvo Cars app tells the head unit's software apart. Ridge's own check is what tells.

**Reported by others.** In the first day after the release, three owners told us how it went in their cars:

| Car | What its owner reported |
|---|---|
| Volvo S60 T6, model year 2020 | Works, in the owner's words, with the phone's map behind the wheel from the second connection |
| Volvo V60 T6 Recharge, model year 2022, system version 5.1.17 as its owner gives it, iPhone 17 Pro with iOS 27 | Works: CarPlay at full height and the phone's map behind the wheel from the second connection, with the reversing camera and a change of drive mode tried |
| Volvo XC90 T6, model year 2016 | Not compatible, in the owner's words. The car took the package, and by what we know of the install that costs it the Gracenote database |

These are the owners' own reports. We have not seen the logs of those cars.

**We want Ridge on more head units, and that starts with someone trying it.** If you drive another model, another model year or a car with the smaller driver display, [install it](docs/install.md), see what Ridge's page says, and tell us in an issue. Trying has a price: the install removes the car's Gracenote music database on any car that takes the package, and the XC90 above took it. A report that says "it works" is as useful to us as one that says "Ridge does not know this car". [Your car](docs/install.md#your-car) tells you what to expect and what to send.

## Where it stands

**Version 1.0.0 was released on 1 January 2027.** It is the version with ten languages, and it carries what the first day in the car asked for.

- **In the car.** The pre-release before it, version 0.10.0, started by itself on three drives of three on its first day and was given the full-height view nine times of nine, and no part of Ridge ended on a fault. Version 1.0.0 went into the same car on the day of its release, and the owner went through the whole app there: the chooser and several of its languages, CarPlay at full height and the map behind the wheel, both switches off and on, and the language kept over a restart of the car. Its logs are not read yet.
- **What did not change.** What Ridge writes in the car's own programs is what 0.10.0 wrote, and nothing else. The small piece that runs inside the car's phone program is byte for byte the one that ran eleven drives in the prototype and the first day of the pre-release.
- **At the desk.** Before it went to the car it passed 1,406 tests on a PC, most of them against a made-up head unit. Four independent machine readers, none of which had written what it read, went through its code and its texts. Sixty of its new rules were broken on purpose, one at a time, to see that something notices: a test did for 59, and the build itself refuses the last. Every page was drawn in all ten languages with the car's own type, to see that each text has room.

[The release notes](CHANGELOG.md) say what is new, what is known about it and what has not been tried yet.

<p align="center">
  <img src="docs/img/language-list.png" alt="Ridge's first page with the list of ten languages open" width="70%">
</p>

*Ridge's first page with the list of languages open. This picture is drawn on a PC from the app's own page files. In the car the letters are the car's own.*

## Install

You need the release file, a USB stick and a few minutes in the car. [Installing Ridge](docs/install.md) has the steps, and tells you what installing costs: it removes the car's Gracenote music database. Volvo's own free update is reported to put a database back. It is not the database our car was delivered with.

## Coming next

- More head units. If yours is not the one above, see "Taking part" below.
- A desktop launcher that prepares the USB stick for your car.
- A way for Ridge to bring the phone's connection up anew by itself. Today a phone that was plugged in before Ridge was ready has to be unplugged and plugged in again.
- Translations read by people who speak the languages.

## How it works

The car already speaks CarPlay, and Ridge builds on that. It asks the phone for a larger picture and for a second one made for the driver display. It takes the pictures the car receives, decodes them with the car's own decoder and draws them itself.

Read more in [How Ridge works](docs/how-it-works.md).

## What it does to the car

While it runs, Ridge writes nothing to the software stored in your car. It changes values in the memory of running programs and in the display's registers, and it places a small piece of its own in the car's phone program. None of that survives a restart of the head unit.

- Before it changes a setting or a pointer, it looks at what is there, and writes only where that is what it expects.
- When the phone leaves, it hands the driver display back to the car. When you turn a switch off, it puts back what that switch changed.
- It counts its own failures, and pauses after two in a row.
- It never connects to the internet.

What stays in the car is the install: Ridge's own files and data folder, and the loss of the car's Gracenote database.

[docs/safety.md](docs/safety.md) tells you what Ridge changes, how it is tested and what is still ahead. As with any modification of a car, you use it at your own risk.

## How it was made

Ridge went from a first idea to both screens working in eight days, with a head unit that restarted itself on day three and a good many visits to the car in between. On the ninth day it ran without a USB stick, and on the tenth it spoke ten languages. [The timeline](docs/timeline.md) tells it as it happened, and [How the work is done](docs/method.md) describes the habits behind it.

<p align="center">
  <img src="docs/img/wrong-colours.jpg" alt="Day five: the first tall picture, shown by the car in green and magenta" width="49%">
  <img src="docs/img/full-screen-holds.jpg" alt="Day seven: CarPlay at full height, with a finger on the screen" width="49%">
</p>

*Left: day five, the first tall picture, in the wrong colours. Right: day seven, CarPlay at full height and a touch that reaches the phone.*

## What is in this repository

| Folder | What it holds |
|---|---|
| `app/` | Ridgelauncher itself, with its build setup, its tests and its language files |
| `tools/` | Our own tools: a packer and inspector for USB app packages, a scanner for what the app brings back from the car, a reader for machine code, and a reader for the head unit's identity |
| `design/` | The design system, the prototype of the app's screens, and the mark |
| `docs/` | How Ridge is installed and built, how it works, what it does to the car, how the work is done, and how it went |
| `packages/` | The record of the version letters our packages have used |

The build setup is our own, and no file from the car's maker is in this repository.

## Building it yourself

The app builds with its own build setup, and its tests run on a PC against a made-up head unit, so you can work on the code without a car. [Building Ridge yourself](docs/building.md) takes you from a fresh copy of this repository to a package for a USB stick.

## Taking part

There are three good ways in, and none of them needs you to write code.

- **Try it on your car.** Another model, another model year, another driver display: install Ridge and tell us what its page said, in an issue. [Your car](docs/install.md#your-car) has the details, and Ridge's logs tell us the rest.
- **Read your language.** Danish, German, Spanish, French, Italian, Dutch, Finnish and Swedish were translated by machine and have not yet been read by someone who speaks them. Each language is one plain text file in `app/lang/`, one line for each text. A better word is a one-line change, and an issue with the line is enough.
- **Ask, correct, report.** Questions, corrections and reports are welcome as issues. If something on these pages is wrong, we want to know.

## Licence

GPL-3.0-or-later. See [LICENSE](LICENSE).

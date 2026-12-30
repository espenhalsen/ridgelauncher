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
  <img src="docs/img/badge-status.svg" alt="Status: working prototype" height="22">
  <img src="docs/img/badge-car.svg" alt="Runs in: Volvo V90, model year 2020" height="22">
  <img src="docs/img/badge-unit.svg" alt="Head unit: Sensus Connect" height="22">
  <img src="docs/img/badge-licence.svg" alt="Licence: GPL-3.0-or-later" height="22">
</p>

<p align="center">
  <a href="docs/how-it-works.md">How it works</a> ·
  <a href="docs/safety.md">Safety</a> ·
  <a href="docs/timeline.md">Timeline</a> ·
  <a href="docs/method.md">How the work is done</a>
</p>

<p align="center">
  <img src="docs/img/guidance-1.jpg" alt="The phone's guidance in the driver display of a Volvo V90" width="100%">
</p>

Ridgelauncher, or Ridge for short, is an open-source app for Volvo cars with Sensus Connect. It lets CarPlay use the full height of the centre screen and puts the phone's own navigation view where the car's map sits in the driver display. It is developed by Halsen Utvikling and released under the GNU General Public License, version 3 or later.

Ridge is an independent project. It is not made or endorsed by Volvo or Apple.

## What you get

- **CarPlay in full height.** The picture runs from the car's top bar down to the climate row, and you tap and swipe in it as usual, with one finger.
- **Your phone's map in the driver display.** The map and turn-by-turn guidance from your phone, right behind the wheel.
- **The car stays the car.** The reversing camera still takes the screen when it needs it, and CarPlay returns by itself afterwards.

<p align="center">
  <img src="docs/img/both-screens-2.jpg" alt="Both screens at once: the phone's map behind the wheel and CarPlay in full height on the centre screen" width="100%">
</p>

## Status

Ridge runs today in a Volvo V90 from model year 2020, on real drives. We release as we go: every version that has proven itself in the car is published here, with notes on what changed.

More models and software versions will follow. Before Ridge changes anything in the car's phone program, it checks that the program is the build it knows. On any other build it changes nothing there.

Coming next:

- One install, then plug in your phone and drive. Today a drive takes a few steps in a fixed order and a USB stick that stays in the car.
- A desktop launcher that prepares the USB stick for your car.
- English and Norwegian in the app.
- A guide to building your own version.

## How it works

The car already speaks CarPlay, and Ridge builds on that. It asks the phone for a larger picture and for a second one made for the driver display. It takes the pictures the car receives, decodes them with the car's own decoder and draws them itself.

Read more in [How Ridge works](docs/how-it-works.md).

## Built to be safe in a car

Ridge writes nothing to the software stored in your car. It changes values in the memory of running programs and in the display's registers, and it places a small piece of its own in the car's phone program. None of that survives a restart of the head unit, so a restart brings the car back to how it was.

- Before it changes a setting or a pointer, it checks that it holds a value it knows.
- After you unplug the phone, when its work for the drive ends, it puts its changes back.
- It never connects to the internet.

[docs/safety.md](docs/safety.md) tells you exactly what Ridge changes, how it is tested and what is still ahead. As with any modification of a car, you use it at your own risk.

## How it was made

Ridge went from a first idea to both screens working in eight days, with a head unit that restarted itself on day three and a good many visits to the car in between. [The timeline](docs/timeline.md) tells it as it happened, and [How the work is done](docs/method.md) describes the habits behind it.

<p align="center">
  <img src="docs/img/wrong-colours.jpg" alt="Day five: the first tall picture, shown by the car in green and magenta" width="49%">
  <img src="docs/img/full-screen-holds.jpg" alt="Day seven: CarPlay in full height, with a finger on the screen" width="49%">
</p>

*Left: day five, the first tall picture, in the wrong colours. Right: day seven, CarPlay in full height and a touch that reaches the phone.*

## What is in this repository

| Folder | What it holds |
|---|---|
| `app/` | Ridgelauncher itself, with its build setup and its tests |
| `tools/` | Our own tools: a packer and inspector for USB app packages, a scanner for what the app brings back from the car, a reader for machine code, and a reader for the head unit's identity |
| `design/` | The design system, the prototype of the app's screens, and the mark |
| `docs/` | How Ridge works, how it is kept safe, how the work is done, and how it went |

The build setup is our own, and no file from the car's maker is in this repository.

## Building it yourself

The app builds with its own build setup, and its tests run on a PC against a made-up head unit, so you can work on the code without a car. `app/README.md` has the commands. A step-by-step guide to building and installing your own version comes with the next release.

## Taking part

Questions, corrections and reports from other cars are welcome as issues. If you want to help bring Ridge to a car we do not know yet, tell us the model, the model year and the software version.

## Licence

GPL-3.0-or-later. See [LICENSE](LICENSE).

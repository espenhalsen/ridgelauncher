# Ridgelauncher

Full-screen Apple CarPlay on the centre screen of a Volvo with Sensus Connect, and the phone's own map in the driver display.

Ridgelauncher, or Ridge for short, is an open-source app for the Sensus Connect head unit. It runs beside the car's own software and writes nothing to the software stored in the car. It is developed by Halsen Utvikling and released under the GNU General Public License, version 3 or later.

This project is not made, endorsed or supported by Volvo or Apple. Their names are used only to say what the app works with.

## Where it stands

Ridge is a working prototype. It runs in one car, a Volvo V90 from model year 2020. In that car it has done two things on real drives, the longest of them 77 minutes:

- CarPlay fills the centre screen from the top bar down to the climate row, and touch works across all of it.
- The phone's own map for an instrument cluster is shown in the driver display, where the car's own map normally sits.

It is not ready for other cars yet, and there is no release to install. A drive still takes a few steps in a fixed order, and a USB stick has to stay in the car. Making it plug and play is the next large piece of work.

## How it works, in short

The car already speaks CarPlay, and Ridge does not replace that. It asks the phone for a larger picture and for a second one meant for the driver display. It takes the pictures the car receives, decodes them with the car's own decoder and draws them itself.

Everything Ridge changes lives in the memory of programs that are already running. Restart the head unit and every change is gone. What stays is the app itself, installed the way the car installs any app, and its own folder of settings and logs.

## Safety

A car is not a place for careless software. These are the rules the app is built under:

- Before it changes anything, it checks that the car's programs are the ones it knows. Where they are not, it leaves them alone.
- It writes a value only where it finds exactly the value it expects, and it keeps a record so that each change can be put back.
- When the phone is unplugged, what was changed is put back.
- It never connects to the internet. The one stream it receives is the picture for the driver display, sent by the phone over the cable.

There is a good deal we cannot claim yet. One car has run it, and not for long. Read [docs/safety.md](docs/safety.md) before you consider using any of this. If you do, it is at your own risk.

## What is in this repository

| Folder | What it holds |
|---|---|
| `app/` | Ridgelauncher itself, with its build setup and its tests |
| `tools/` | Our own tools: a packer and inspector for USB app packages, a scanner for what the app brings back from the car, a reader for machine code, and a reader for the head unit's identity |
| `design/` | The design system, the prototype of the app's screens, and the mark |
| `docs/` | How the app is kept safe. Pages on how it works and how the work has been done will follow |

The build setup is our own, and no file from the car's maker is in this repository.

## Building and testing

`app/README.md` says how to build the app and how to run its tests. The tests run on a PC against a made-up head unit, so you do not need a car to work on the code.

## Taking part

The project is young and the code changes quickly. Questions, corrections and reports from other cars are welcome as issues. If you want to help with a car we do not know yet, say which model, model year and software version you have.

## Licence

GPL-3.0-or-later. See [LICENSE](LICENSE).

# How Ridge works

Ridge does not bring its own CarPlay. The car already has one, and Ridge builds on it. This page explains what the car does by itself, what Ridge adds, and which parts the app is made of.

## What the car does by itself

The head unit runs a program for the phone link. When you plug in your phone, that program tells the phone how large the screen is, receives the phone's picture as a stream of video, decodes it with the head unit's own decoder and shows it in a window of 748 by 480 points. The centre screen is 768 by 1024, so CarPlay gets less than half of it.

The driver display has a window for the car's own map. CarPlay has a view made for exactly that kind of window, a map with turn-by-turn guidance for an instrument cluster, but the car never asks the phone for it.

## Full height on the centre screen

Before the phone connects, Ridge changes the size the car is about to tell it, from 748 by 480 to 748 by 856. The phone then draws CarPlay that tall.

The car's own window cannot show a picture of that height, so Ridge shows it instead. It reads the video from the same place in memory where the car receives it, decodes it with the head unit's decoder and draws it in its own view, which the car lets an app open at full height. A touch on that view is handed to the phone through the car's own touch library, one finger at a time.

When the car needs the screen for the reversing camera, it takes it. Ridge steps back, and when the car is done it asks the phone to draw for it again.

## The phone's map in the driver display

Ridge adds a second screen of 640 by 384 to what the car tells the phone. The phone answers by opening a second stream of video for it, with its map view for an instrument cluster.

That stream arrives inside the car's own program for the phone link, so a small piece of Ridge runs there. It receives the stream, reads it with the same routines the car uses for the main picture, and passes the pictures out to the rest of Ridge. Ridge decodes them with a second instance of the head unit's decoder and draws them into memory of its own.

The display unit has a layer for the driver display's map. Ridge points that layer at its own pictures. When the phone leaves, it points the layer back at the car's map.

## The parts

- **The face** is the app you see on the centre screen. It is written for the car's own Qt, and it decodes and draws both pictures.
- **The worker** is a second copy of the same program without a screen. It makes the changes in memory, writes down what would not put itself right, and puts the changes back when the drive's work ends. Keeping it apart from the face means that a fault in drawing ends the face and leaves the worker to clean up.
- **The piece** is the small part that runs inside the car's program for the phone link. It adds the second screen to what the car tells the phone, receives the stream that follows, and passes the pictures out.

## The USB stick, for now

The prototype takes its orders from a plan on a USB stick: which parts may run, and what to bring back. The same stick carries the logs home, and that is how each visit to the car is read afterwards. This is how a prototype is steered. It goes away when Ridge becomes plug and play.

## What Ridge leaves alone

Ridge writes nothing to the software stored in the car, and it never connects to the internet. [Safety](safety.md) says exactly what it changes and how each change is put back.

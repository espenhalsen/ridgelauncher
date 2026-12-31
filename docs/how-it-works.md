# How Ridge works

Ridge does not bring its own CarPlay. The car already has one, and Ridge builds on it. This page explains what the car does by itself, what Ridge adds, and which parts the app is made of.

## What the car does by itself

The head unit runs a program for the phone link. When you plug in your phone, that program tells the phone how large the screen is, receives the phone's picture as a stream of video, decodes it with the head unit's own decoder and shows it in a window of 748 by 480 points. The centre screen is 768 by 1024, so CarPlay gets less than half of it.

The driver display has a window for the car's own map. CarPlay has a view made for exactly that kind of window, a map with turn-by-turn guidance for an instrument cluster, but the car never asks the phone for it.

## Full height on the centre screen

Before the phone connects, Ridge changes the size the car is about to tell it, from 748 by 480 to 748 by 856. The phone then draws CarPlay that tall.

The car's own window is 480 points high and cannot be used for a picture that tall, so Ridge shows it instead. It reads the video from the same place in memory where the car receives it, keeps those pictures from the car's own player while it does, decodes them with the head unit's decoder and draws them in its own view, which the car lets an app open at full height. When a phone that was told the taller size connects, Ridge asks the car for that view by itself, the way the car's own apps do from a button. A touch on the view is handed to the phone through the car's own touch library, one finger at a time.

When the car needs the screen for the reversing camera, it takes it. Ridge steps back, and when the car is done it asks the phone to draw for it again.

## The phone's map in the driver display

Ridge adds a second screen of 640 by 384 to what the car tells the phone. The phone answers by opening a second stream of video for it, with its map view for an instrument cluster.

That stream arrives inside the car's own program for the phone link, so a small piece of Ridge runs there. It receives the stream, reads it with the same routines the car uses for the main picture, and passes the pictures out to the rest of Ridge. Ridge decodes them with a second instance of the head unit's decoder and draws them into memory of its own.

The display unit has a layer for the driver display's map. Ridge points that layer at its own pictures. While the phone's first picture is on its way, Ridge fades its own mark in there, lets it stand for two seconds and fades it out over the map. When the phone leaves, it points the layer back at the car's map.

## The parts

- **The face** is the app you see on the centre screen: a page with the state of things and two switches. It is written for the car's own Qt, and it decodes and draws both pictures.
- **The worker** is a second copy of the same program without a screen, started by the face. It makes the changes in memory, writes down what would not put itself right, and puts things back when the phone leaves, when a switch is turned off and when its work ends. It stays for as long as the head unit is up. Keeping it apart from the face means that a fault in drawing ends the face and leaves the worker to clean up.
- **The piece** is the small part that runs inside the car's program for the phone link. It adds the second screen to what the car tells the phone, receives the stream that follows, and passes the pictures out.

## Starting by itself

About a minute after the head unit has started, the car starts Ridge again by itself, as it seems to do with the app that was used last. Ridge starts its worker within a second, and its page is on the screen some fifteen seconds later. The worker does what the two switches say, for every phone that connects, until the car is switched off.

A program that starts by itself in a car needs a way to stop itself. Ridge keeps a small record of its starts. If the head unit goes down within a minute of a start or of a phone connecting, the next start counts it. If the worker stops on a fault, the page counts it some seconds later, or the next start does where no page is up. One drive without a failure clears the count. After two failures in a row Ridge pauses, puts back what it changed, then changes nothing, and says so on its page until you tell it to start again. The very first start also tests that a fault in Ridge's own program ends that program and nothing else: it starts a copy of itself that faults on purpose and watches what happens.

## The USB stick

The prototypes took their orders from a plan on a USB stick: which parts may run, and what to bring back. That is still how Ridge is steered during development, and a stick with a folder named `RIDGE` still takes over. In daily use the stick has one job left: put one in while Ridge is at work and its page is on the screen, and Ridge moves its logs onto it. [Installing Ridge](install.md) says why it must not be in the car when Ridge starts.

## What Ridge leaves alone

While it runs, Ridge writes nothing to the software stored in the car, and it never connects to the internet. Installing it is the one step that changes anything of the car's own on its storage. [Safety](safety.md) says plainly what Ridge changes, what stays and how each change is put back.

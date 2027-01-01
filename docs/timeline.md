# Timeline

Ridge went from a first idea to both screens working in eight days at the end of December 2026, to its first release on the ninth, and to version 1.0.0 on the tenth. This is how it went, including the parts that failed. The photographs are from the car. Names of streets and places, of the phone and of a playlist have been removed from them, or cannot be read.

## 23 and 24 December: getting to know the car

- The project starts with its working rules and the first research.
- The car's and the head unit's identity are read from the car's own menus, and the car's own log export to a USB stick is tried.

## 25 December: the first run, and a restart

- Version 0.1 is installed and started. A third of a second after its tile is opened, the head unit restarts itself. The app had used the car's graphics before we understood them.
- From here on the app runs without a screen until we know how the car wants an app to draw.
- What we do not know yet: the install has removed the car's Gracenote music database. The car says so the next day, with an error message.

![Ridge among the car's own apps](img/first-install.jpg)

*14:25. Ridge among the car's apps for the first time. A moment later its tile was opened, and the head unit restarted.*

## 26 December: reading

- The second run works for six minutes without a screen and brings back what was new to us.
- The third run, during a drive, carries out its whole plan and ends by itself: 19,765 items read from the head unit.

## 27 December: a picture of our own, and the first change

- Version 0.3 runs during a phone session.
- Version 0.4 shows its own picture through the car's own Qt, and version 0.4.1 is given the large view by the car at a touch.

![The app's own picture in the large view](img/own-picture.jpg)

*17:13. The app's own picture, in the large view the car gives it. It is reading from the car and counting what it has copied.*
- In the evening comes the first change in memory, first proven on our own program and then on two numbers in the car's phone program.
- Late at night the phone is told that the screen is taller. It draws the taller picture. The car shows the top 480 lines of it, in the wrong colours.

![The phone's picture in green and magenta](img/wrong-colours.jpg)

*22:49. The phone has drawn a taller picture. The car shows the top of it in its usual window, in green and magenta.*

## 28 December: colours, and a measuring visit

- Three numbers put the colours right.
- The display driver does not answer the way our reading at the desk said it would, so nothing is written to it.

![The driver display with the car's own map](img/the-cars-own-map.jpg)

*12:02. What the driver display shows by itself: the car's own map. This is the window Ridge would fill two days later.*
- A measuring visit in the evening shows the phone's picture at full height and in the right colours, but behind the car's own picture.

## 29 December: full screen

- At half past one at night the car's own phone window is opened to full height for 73 seconds. A tap in its upper part reaches a tile of the car's that lies underneath. The car's own window can show the picture but cannot be used that way, so Ridge needs a view of its own.

![The car's own phone window opened to full height](img/window-opened.jpg)

*01:31. The car's own phone window, opened to full height for the first time.*

![The phone's picture green again in the usual window](img/green-again.jpg)

*01:33. The car has laid its screen out anew and taken its window back. The picture is green again.*
- At noon Ridge draws the phone's picture in its own view, at 748 by 856 and in the right colours. It holds for three or four seconds at a time.

![The phone's picture in Ridge's own view](img/ridges-own-view.jpg)

*12:13. The phone's picture in Ridge's own view, in the right colours.*
- In the afternoon the picture comes up for half a second before the app steps back, because one set of numbers in the car was not what it expected.
- At 16:48 it holds: 27 minutes of driving with CarPlay at full height, and 157 touches that reach the phone.

![CarPlay at full height with a finger on the screen](img/full-screen-holds.jpg)

*16:51. CarPlay at full height, and a touch that reaches the phone.*
- In the evening full screen works at every drive, and the picture comes back by itself after the reversing camera.

## 30 December: the driver display

- Two machine readers that did not write the code read it and find nineteen faults. One of them would have kept the first step from ever working. They are fixed, and the tests are changed so that such a fault cannot hide again.
- At 02:20 at night the phone's own map view appears in the driver display, between the two instruments. On the second drive it stays there for 77 minutes.

![The measuring card in the driver display](img/card-in-the-driver-display.jpg)

*02:20. The first thing Ridge shows in the driver display is a measuring card of its own. It told us which part of the picture the display shows.*

![The phone's map in the driver display](img/map-in-the-driver-display.jpg)

*The same minute: the phone's own map view, where the car's map normally sits.*

![Both screens, with a route offered on the centre screen](img/both-screens-1.jpg)

*02:21. Both screens at once, with CarPlay at full height on the centre screen.*

![Both screens showing the map](img/both-screens-2.jpg)

*02:23. The same map on both screens, each in the view the phone draws for it.*

![Guidance in the driver display while driving](img/guidance-1.jpg)

*02:29. On the road, with the phone's guidance behind the wheel.*

![The next turn in the driver display](img/guidance-2.jpg)

*02:30. The next turn, shown the way the phone draws it for an instrument cluster.*

## 31 December: without the stick, and the first release

- Version 0.10 is built in one night. It needs no stick in the car: the car starts it, a page of its own has two switches, and a count of failed starts makes it pause after two failures in a row.
- The code is read six times that night by machine readers that had not written it, the first reading what the version before had left, the second everything that was new, each of the four after it the fixes that came out of the reading before. Every round finds something real, and the rule that counts failed starts is written five times before a reader finds the count right.
- In the car that day: the car starts Ridge by itself on three drives of three, gives it the full-height view nine times of nine, and the Ridge mark fades in behind the wheel before the map. No part of Ridge ends on a fault.
- The same afternoon, version 0.10.0 is published as a pre-release of 1.0.0.

## 31 December, evening, and 1 January 2027: ten languages, and version 1.0.0

- On the afternoon of the first release, the owner asks for a choice of language: a flag on Ridge's page that opens a list. By night the page speaks ten languages. Each one is a plain text file, and the build draws the ten flags itself.

![Ridge's first page with the list of ten languages open](img/language-list.png)

*The list of languages, drawn on a PC from the app's own page files.*
- Four machine readers go through it. One of them finds, in Qt's own source, a likely cause of a rare warning that the first day's logs had left unexplained: the page could be handed a new state while it was still taking the one before.
- Sixty of the new rules are broken on purpose to see that a test notices. Two tests turn out to try less than they said, and are made sharper.
- In the car the next afternoon, the car answers that the version before cannot be uninstalled. After a restart of the car it is gone.
- Then the car answers that it cannot read the new package. The reason is found in ten minutes, by reading the car's own installer: the package counted its files in decimal, and the car reads that count in hexadecimal. Up to nine files the two look the same. This was our first package with ten.
- Sixteen bytes later the package goes in, and version 1.0.0 is published the same day.


# Timeline

Ridge went from a first idea to both screens working in eight days at the end of December 2026. This is how it went, including the parts that failed. The photographs are from the car. Street names, place names and road numbers have been removed from them.

## 23 and 24 December: getting to know the car

- The project starts with its working rules and the first research.
- The car's and the head unit's identity are read from the car's own menus, and the car's own log export to a USB stick is tried.

## 25 December: the first run, and a restart

- Version 0.1 is installed and started. A third of a second after its tile is opened, the head unit restarts itself. The app had used the car's graphics before we understood them.
- From here on the app runs without a screen until we know how the car wants an app to draw.

## 26 December: reading

- The second run works for six minutes without a screen and brings back what was new to us.
- The third run, during a drive, carries out its whole plan and ends by itself: 19,765 items read from the head unit.

## 27 December: a picture of our own, and the first change

- Version 0.3 runs during a phone session.
- Version 0.4 shows its own picture through the car's own Qt, and version 0.4.1 is given the large view by the car at a touch.
- In the evening comes the first change in memory, first proven on our own program and then on two numbers in the car's phone program.
- Late at night the phone is told that the screen is taller. It draws the taller picture. The car shows the top 480 lines of it, in the wrong colours.

## 28 December: colours, and a measuring visit

- Three numbers put the colours right.
- The display driver does not answer the way our reading at the desk said it would, so nothing is written to it.
- A measuring visit in the evening shows the phone's picture at full height and in the right colours, but behind the car's own picture.

## 29 December: full screen

- At half past one at night the car's own phone window is opened to full height for 73 seconds. A tap in its upper part reaches a tile of the car's that lies underneath. The car's own window can show the picture but cannot be used that way, so Ridge needs a view of its own.
- At noon Ridge draws the phone's picture in its own view, at 748 by 856 and in the right colours. It holds for three or four seconds at a time.
- In the afternoon the picture comes up for half a second before the app steps back, because one set of numbers in the car was not what it expected.
- At 16:48 it holds: 27 minutes of driving with CarPlay in full height, and 157 touches that reach the phone.
- In the evening full screen works at every drive, and the picture comes back by itself after the reversing camera.

## 30 December: the driver display

- Two reviewers who did not write the code read it and find nineteen faults. One of them would have kept the first step from ever working. They are fixed, and the tests are changed so that such a fault cannot hide again.
- At 02:20 at night the phone's own map view appears in the driver display, between the two instruments. On the second drive it stays there for 77 minutes.

![The measuring card in the driver display](img/card-in-the-driver-display.jpg)

*02:20. The first thing Ridge shows in the driver display is a measuring card of its own. It told us which part of the picture the display shows.*

![The phone's map in the driver display](img/map-in-the-driver-display.jpg)

*The same minute: the phone's own map view, where the car's map normally sits.*

![Both screens, with a route offered on the centre screen](img/both-screens-1.jpg)

*02:21. Both screens at once, with CarPlay in full height on the centre screen.*

![Both screens showing the map](img/both-screens-2.jpg)

*02:23. The same map on both screens, each in the view the phone draws for it.*

![Guidance in the driver display while driving](img/guidance-1.jpg)

*02:29. On the road, with the phone's guidance behind the wheel.*

![The next turn in the driver display](img/guidance-2.jpg)

*02:30. The next turn, shown the way the phone draws it for an instrument cluster.*

# How the work is done

A head unit is part of a car, and software for it has to be made with more care than most. These are the working habits behind Ridge.

## Read first, write later

The first versions of the app only read. They listed what is on the head unit and brought back copies of the programs Ridge has to work with, so that they could be studied at the desk with our own tools. Nothing was changed in the car before we knew how it would be undone: every change Ridge makes is in memory, and a restart of the head unit clears it.

None of the car's files are in this repository. Only what we learned from them is.

## A made-up head unit

Every part of Ridge runs on a PC first, against a stand-in that behaves the way the head unit does. The stand-in has the same memory to search, the same calls to answer and the same ways to fail. A version goes to the car when it has passed there.

## Rules, and tests that prove them

The app is written under rules, such as: write one value at a time, look at what is there before changing it, and write down what would not put itself right. The rules have tests.

To know that a test really guards its rule, we break the rule on purpose in a copy of the code and run the tests. If nothing fails, the test is not good enough. The few rules that no test can catch are listed and held by review.

## Readers who did not write it

Code that runs inside the car's own programs is read by reviewers who did not write it. Their findings are listed one by one, with what was done about each. The same goes for what we say in public: these pages are checked against the code by a reader who did not write it. The most serious fault in the version that first showed the phone's map in the driver display was found this way, at the desk, the evening before the drive. The fixes that followed went to the car read by their author only, and get their own review before the next release.

## One step at a time in the car

Each new kind of change gets its own visit to the car, and each step says in the log whether it held. A visit that fails still brings back what is needed to understand why. The owner of the car approves every new kind of change before it is made, line by line.

## Every claim says how it is known

In our notes each statement is marked as one of three things: verified by us, stated by a source, or our own inference. A guess is never written as a fact.

## Standing on the work of others

Others have published programs for this head unit, and we learned from what they made public. Ridge takes facts and methods from there. Its code is our own, and nothing is copied.

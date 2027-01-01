# How the work is done

A head unit is part of a car, and software for it has to be made with more care than most. These are the working habits behind Ridge.

## Read first, write later

The first versions of the app only read. They listed what is on the head unit and brought back copies of the programs Ridge has to work with, so that they could be studied at the desk with our own tools. Nothing was changed in the memory of the car's programs before we knew how it would be undone: every such change is cleared when the head unit starts anew. One thing was changed without our knowing it: the first install removed the car's Gracenote music database.

None of the car's files are in this repository. Only what we learned from them is.

## A made-up head unit

Every part of Ridge runs on a PC first, against a stand-in that behaves the way the head unit does. The stand-in has the same memory to search, the same calls to answer and the same ways to fail. A version goes to the car when it has passed there.

## Rules, and tests that prove them

The app is written under rules, such as: write one value at a time, look at what is there before changing it, and write down what would not put itself right. The rules have tests.

To know that a test really guards its rule, we break the rule on purpose in a copy of the code and run the tests. If nothing fails, the test is not good enough. The few rules that no test can catch are listed and held by review.

## Readers who did not write it

Code that runs inside the car's own programs is read by readers that did not write it. Their findings are listed one by one, with what was done about each. The same goes for what we say in public: these pages are checked against the code by a reader that did not write them.

These readers are machines. Each one is started anew, is given only what there is to read and the facts to hold it against, and has written nothing of what it reads. They find real faults, and they are not a person's eyes on the code. If you read Ridge's code or its pages and find something, that is what this repository is open for. The most serious fault in the version that first showed the phone's map in the driver display was found this way, at the desk, the evening before the drive. For the first release the code was read six times in one night and once more after the first day in the car: the first reader read what the version before had left, the second everything that was new, and each one after that the fixes that came out of the reading before. Each found something real. The last two faults that were found are in the release, named among its known issues.

## One step at a time in the car

Each new kind of change gets its own visit to the car, and each step says in the log whether it held. A visit that fails still brings back what is needed to understand why. The owner of the car approves every new kind of change before it is made, line by line.

## When the car says no

When the car answers something we did not expect, we read the car's own program before we guess. The first package of version 1.0.0 was refused with "could not read the file". Everything we had read about the package's format said that the count of files at its head is written in decimal. The car's own installer, which we hold a copy of outside this repository, converts that count in base sixteen and gives the file up when it finds fewer records than the count says. Ten files had looked like sixteen. The format had stood as a fact for a week because every package before had nine files or fewer, where the two ways of writing are the same.

## Every claim says how it is known

In our notes each statement is marked as one of three things: verified by us, stated by a source, or our own inference. A guess is never written as a fact.

## Standing on the work of others

Others have published programs for this head unit, and we learned from what they made public. Ridge takes facts and methods from there. Its code is our own, and nothing is copied.

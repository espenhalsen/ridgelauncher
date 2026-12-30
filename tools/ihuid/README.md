# ihuid

Reads the identity of the head unit through the car's diagnostic socket: its hardware and software part numbers. Python 3.10 or newer, standard library only.

**Status (2026-12-25): tested against its own stand-in for a car. It has never been connected to a car.** This is the tool for test T-0002, which waits for the cable.

```
cd tools\ihuid
python -m ihuid demo                          try it against a stand-in on this PC
python -m ihuid discover                      who answers on the network cable
python -m ihuid read --host ADDRESS           read the head unit's identity
python -m ihuid read --host ADDRESS --save    the same, and keep the complete answers in private\t-0002\
python -m unittest discover -s tests          11 tests
```

## What it sends, and what it cannot send

Cars of this age carry diagnostics over Ethernet on two pins of the diagnostic socket (the protocol is called DoIP). The tool does four things:

1. It asks on the cable who is there. The car answers with its address and its VIN.
2. It opens a connection and asks for it to be routed to the control units.
3. It sends one kind of request to the head unit: "read the value stored under this identifier" (service `0x22` of the diagnostic standard).
4. It shows the answers.

It cannot change a session, unlock anything, write, start a routine, reset a unit or transfer data. Those are other service numbers, and the one place where a request leaves the PC ([`Connection.request`](ihuid/doip.py)) passes it through [`uds.guard`](ihuid/uds.py), which refuses every service number except `0x22`. A test sends six such requests and checks that not one byte of them arrives at the stand-in.

A read request changes nothing in the unit. A unit that does not know an identifier answers "no such identifier", which is a normal answer and does no harm.

## What it asks for

The nineteen identifiers the standard reserves for identity (software number and version, hardware number, supplier's numbers, system name and so on), and sixteen in the car maker's own range, `F120` to `F12F`. What our car stores under the maker's own identifiers is not known; whatever comes back is shown as text where it is text, and always as bytes.

## Privacy

The VIN, serial numbers and dates identify the car. `discover` shows only the first six characters of the VIN. `read` hides those values on the screen. `--show-identifying` shows them, and `--save` writes everything to `private\t-0002\`, which is not in version control (rule 8).

## What is assumed and not yet known

- The head unit's address on the car's network, `0x1201`. It is the address written in the unit's own software files according to a public description; it has not been seen on our car. `--target` changes it.
- That the car's gateway grants routing to a tool with the address `0x0E80` and the default activation type. `--source` changes the address.
- That the PC gets an address on the cable by itself. The network port has to be set to obtain an address automatically; the car and the PC then both pick addresses in the `169.254` range.
- That the protocol version is the 2012 one.

If any of these is wrong, the tool says what the car answered instead, and nothing is harmed.

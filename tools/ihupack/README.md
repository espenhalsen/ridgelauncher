# ihupack

Builds, inspects and verifies USB app packages for the Sensus Connect head unit. Python 3.8 or newer, standard library only. It never talks to a car; it reads and writes files.

The package format is what this tool's own code and tests describe: `ihupack/vbf.py` for the container and `ihupack/descriptor.py` for the list of files a package installs.

## Run

From this folder:

```
python -m ihupack selftest
python -m unittest discover -s tests
```

## Build a package

```
python -m ihupack build -f ManifestFile.ini -f App.exe -f icon.png --package-id 0x48410001 --ledger ../../packages/ledger.json -o MyApp.vbf
```

- `--package-id` decides where the files land: `\HDD3\Qt\<id>\app\`. The tool refuses any destination that resolves elsewhere, unless `--unsafe-destination` is given.
- `--ledger` records every version string that has been used and picks a fresh one. The head unit skips a package whose version equals the one it has recorded, so a version must never be reused by accident. `--version` sets one by hand.
- `--dry-run` shows the report without writing a file.
- Every package is read back and checked before it is written.

## Inspect any VBF file

```
python -m ihupack inspect some.vbf
python -m ihupack inspect some.vbf --json
```

Works on any file in the VBF container format, including manufacturer files: it prints the header, checks the body CRC-32 and every block CRC-16, and if block 0 is an install descriptor it lists each file, where the unit would write it, and whether its checksum matches. A manufacturer's package whose blocks are packed is read too: the descriptor is unpacked, and so is every block small enough to unpack here, to check its CRC-16; for the large ones a line says that they were not. For an app package it also checks the manifest encoding, the icon sizes and that the named program is present.

## Write a manifest

```
python -m ihupack manifest --package-id 0x48410001 --part-number 48410001AA --program App.exe --name "My app"
```

Writes `ManifestFile.ini` as UTF-16LE with a byte-order mark and CRLF line endings, which is what the unit's app framework expects.

## Copy to a stick

```
python -m ihupack to-stick MyApp.vbf D:\
python -m ihupack check-stick D:\MyApp.vbf --sha256 <hash printed by to-stick>
```

`to-stick` forces the data to the device and reads it back. Eject the stick, insert it again and run `check-stick`: a hash taken straight after a copy can come from the write cache while the stick is still incomplete.

## What is verified

- 35 unit tests: checksums against their definitions, exact header text, round trips, detection of damage anywhere in a package, destination rules, manifest encoding, the version ledger, the packing of a manufacturer's blocks, and a package laid out like a manufacturer's.
- Volvo's own Gracenote update for the project's car was read with it on 2026-12-25: header, whole-body checksum, and the unpacked descriptor with its six files.
- Four packages built by this tool are byte-for-byte identical to the same packages built by the published reference tool (`tests/test_reference_vectors.py`).

On a head unit: every version of Ridgelauncher that has been in the project's car was packed with this tool, version 0.10.0 among them. No other head unit has been tried.

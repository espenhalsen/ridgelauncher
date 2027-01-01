Ridgelauncher is a launcher for the centre screen of a car: one start screen with large tiles, from which the driver opens a full-height phone picture, sends the phone's map to the driver display, and reaches settings and tools. It is developed by Halsen Utvikling.

The system is built on the principles of an editorial system the same developer already uses (neutral first, square surfaces, borders in place of shadows, bold uppercase labels) and adapts them to a screen that is read at arm's length, in the dark, in glances.

## Content fundamentals

**Names, used exactly.** *Ridgelauncher* is the product; write it in full the first time on a screen or page. *Ridge* is its short form, used on the tile and in the status line. Do not coin others. The developer is *Halsen Utvikling*.

**Language.** English first, then the language the driver chooses (from version 1.0; until then Norwegian first, and Norwegian alone on the car's screen). Every string exists in English before it exists anywhere else, by a key of its own; each other language is a file with the same keys, and no string is written into a screen. The car does not say which language its own screens speak, so the launcher starts in English and remembers what the driver chose. A language is added only when every one of its strings has room where it stands: a string that is cut, or that fills its room to the edge, is written shorter, in that language.

**Say what is true now.** A state word changes when the thing it describes has been observed, not before. The state words are `CONNECTED`, `NOT CONNECTED`, `WAITING`, `ON`, `OFF` and `STOPPED` (in Norwegian `TILKOBLET`, `IKKE TILKOBLET`, `VENTER`, `PÅ`, `AV` and `STOPPET`; `FEIL` where something failed), and for work the launcher does itself, on the screen for that work, `KJØRER`, `FERDIG` and `STOPPET`. Nothing is described as working until it has worked on a car.

**Voice.** Plain and short. Second person, informal: "Koble telefonen til den nederste USB-porten." A fact first, then what to do. No hype words, no exclamation marks, no emoji, no apology.

**Length.** A tile title is one to three words. A description is one sentence. A button says what happens in one or two words: "Start", "Avbryt", "Fjern".

**Casing.** Sentence case for titles, descriptions and buttons. UPPERCASE only in the `label` style: tile eyebrows, state words, readout terms, segment names.

**Numbers.** Figures are set in `readout` with tabular numerals. Sizes are written with a multiplication sign and spaces: `748 × 856`. Dates are written out in text (`24. desember 2026`) and ISO in technical readouts (`2026-12-24`).

**Other people's names.** The car and the phone are made by others. Their product names are used only as plain words to say what something works with, never as branding, and no logo, typeface or screen design of theirs is drawn. The picture the phone sends is the phone's; this system never styles it, covers it or imitates it.

## Visual foundations

**The idea.** A quiet instrument. Slate on slate, hard edges, large type, one hue. The screen should take as little attention as a well-labelled switch panel.

**Colour.** Build almost everything from `ground`, `surface`, `line`, `line-strong`, `ink`, `ink-soft` and `ink-muted`. Selection is a full inversion to `inverse` with `on-inverse` text; it is never a tick, a glow or a colour. `signal` is the one hue and is spent once per screen, on the thing that is live right now. `ok`, `warn` and `alert` mean a state and nothing else, and always stand beside the word for that state, so that colour is never the only carrier. Text on a fill uses that fill's `on-` token.

**Flags.** A flag stands beside a language in the chooser of language, and nowhere else. It is a picture of a thing in the world, as the phone's picture is, and so has its own colours: it is the one thing on a screen of the launcher's that is neither slate nor `signal` nor a state colour, and it means a language and nothing else. It is drawn flat, with square corners, three to two whatever the country's own measures are, `flag-w` by `flag-h` and never larger, inside a frame one `border-width` wide in `line-strong`, so that a flag with a dark or a white edge still has one. A flag is a country and not a language: it never stands without the language's own name, or its two-letter code, beside it. The flags are drawn from their own measures (`app/flags.py`); no picture is fetched from anywhere.

**Themes.** `night` is the primary theme and the one the launcher starts in: the darkest slate as ground, so the display does not light the cabin. `day` exists for the car's bright display mode. Both are the same layout with different values.

**Type.** The platform's own sans, so that nothing is fetched and the launcher sits beside the car's own screens without a second typeface. Titles are bold with tight tracking. Labels are bold, uppercase and widely tracked. `small` (20px) is the floor: no text that is meant to be read is set smaller.

**Shape.** Every surface is square: `radius-none`, with no exception for buttons or switches. Structure comes from 1px frames in `line-strong` and hairlines in `line`. There are no shadows, no gradients, no blur and no texture.

**Spacing.** The `space-` scale only. `space-2` between tiles, `space-6` inside tiles and rows, `space-8` between groups. Lay siblings out with gap, not margins.

**The screen.** The centre screen is 768 × 1024 pixels, portrait. The car draws its own status bar across the top (`status-h`) and its own climate bar across the bottom (`climate-h`). The launcher never draws over either. What is left is the stage, `stage-h` high. The phone picture is `phone-w` wide; as the car ships it is `phone-stock-h` high and starts at `phone-stock-y`; the target is `phone-full-h`, the whole stage. These are the car's own numbers: asked for its largest view, the car gave an app the area 748 × 856, 10 in from the left and 56 down (2026-12-27). The car's own apps begin their largest view 8 further down and use the whole width, 768 × 848 from 64 (`car-view-h`, `car-view-y`); the launcher's large view is drawn there too, inside the stage.

**The car's large tile.** When a tile of the car's start screen is large, the car writes the tile's two lines of text itself, in a band `car-tile-band-h` high across its top, to the right of a rail `car-tile-rail-w` wide where the car's own apps have their mark and their buttons. The launcher keeps that make-up when it is drawn in such a tile: the mark, `car-tile-mark` a side, at the head of the rail; a button, when there is one, at the foot of the rail; nothing at all in the band, and no title of its own, since the car has written it. Everything else begins below the band and to the right of the rail. In the car's larger views, where the car writes nothing, the launcher has the whole area and writes its own title.

**Touch.** Anything that is touched is at least `touch-min` high and spans the width of its column. Targets do not sit closer together than `space-2`.

**States.** A pressed control takes `surface-raised` for `dur-press`. A selected control inverts. A control that cannot be used yet has a dashed `border-strong` frame, `ink-muted` text and a sentence beside it that says why. Focus is a solid `border-strong` frame in `signal-ink`.

**Motion.** Everything that changes fades, and nothing else moves: nothing slides, scales, bounces or loops. A screen replaces another with a `dur-screen` fade on `ease-standard`; a control turns in `dur-press`; the launcher's page fades out before the phone picture comes and in again when the phone leaves (`dur-picture`). One fade runs without a touch, because the driver caused it by connecting the phone: **the mark in the driver display**. When the phone's map is on its way the window goes black, the mark fades in over `dur-mark-in`, stands for `dur-mark-hold`, and fades out over `dur-mark-out` while the phone's map fades in under it; when the phone leaves, the map fades out over `dur-mark-leave` and the car has its window again. It runs once for each connection and never loops. (Changed on 2026-12-31 by the owner's word, decisions D-112 and D-120: until then nothing moved by itself.)

## In the car

These rules come before any other choice in this system.

- **One job per screen.** A screen that needs reading for more than a glance is a screen for a parked car.
- **No typing while moving.** Text entry and long lists are available only when the car is parked.
- **The car's bars stay.** Climate and status are never covered, dimmed or restyled.
- **The car's own words stay.** Where the car writes on a tile, nothing of the launcher's is drawn under it or over it.
- **The car's alerts win.** Anything the car itself puts on screen, such as the reversing camera, replaces the launcher at once.
- **Night first.** Every screen is designed in `night` and then checked in `day`.

## Iconography

There is no icon set. Use words. Where a mark is needed, use the small square state mark: filled in `ok`, `warn` or `alert` beside its word, hollow in `line-strong` when nothing is known. The name is set in `sans` at weight 700.

**The mark.** Ridgelauncher carries the mark of its developer, Halsen Utvikling: a cross of square blocks with an open square in the middle. It is white on dark surfaces and black on light ones, and it comes as the `Logo` component and the files in the Logos asset group. Give it one fifth of its width as clear space on every side, never show it under 48px, and show it once per screen.

## Never

- A rounded corner, a shadow, a gradient or a blur.
- A second hue, or `signal` twice on one screen. (A flag beside a language is a picture, not a hue of the interface: see Flags.)
- A flag without the language's name or code beside it, a flag larger than `flag-w` by `flag-h`, or a flag used for anything but a language.
- Colour as the only sign of a state.
- A mark, lettering or screen layout that could be taken for the car maker's or the phone maker's own.
- The mark in `signal` or a state colour, or mirrored, rotated, outlined, stretched or with rounded corners.
- Anything drawn over the phone picture, the status bar or the climate bar.
- Text under 20px that the driver is meant to read.
- Animation that runs without a touch, other than the one fade of the mark in the driver display when the phone has been connected.
- Anything that slides, scales, bounces or loops.

## Open items

- The heights of the status bar and the stage, and the width and inset of the phone picture, are the car's own: it gave them to the launcher when the launcher asked for its largest view (2026-12-27; until then this system had 72 and 840 from a public description of an older hardware generation). The stock phone picture was measured from photographs of the target car and from what the car's phone program holds. Two screens of the launcher's have been shown on the car: the status picture in the car's large tile, and the same in the car's largest view, both on 2026-12-27.
- On the car's screen the `night` ground reads as a deep blue beside the car's own tiles, which are neutral greys (seen in the owner's photographs of 2026-12-27; a phone camera in a dark car makes it stronger than the eye does). The owner has seen it on the car and keeps it as it is (2026-12-27).
- The two measures of the car's large tile, `car-tile-rail-w` and `car-tile-band-h`, are read from the car's own app files and agree with where the car's two lines stood in the owner's photograph of the large tile. They have not been seen with the corrected picture in the car.
- The phone picture has not been shown at `phone-full-h` on the car. That is the target, not something seen.
- The type sizes were chosen for reading at arm's length and have not been checked in a car.
- (Settled on 2026-12-30, from the car.) The driver display's map window is a picture of 640 by 480 of which the rows from about 39 to about 417 show, with the two round instruments lying over its sides (about 96 points of each side at the height of their middles). The phone's own view for it is 640 by 384. The mark is shown 216 points a side, its own measure, with its middle at x 320 and row 228.
- The platform's `sans` on the head unit is the car's own default face for apps (read from the unit's files on 2026-12-27; the launcher names no face and ships none). How the launcher's sizes and weights look in it has not been seen on a car.
- The vector mark has hard corners. The developer's original softens them by about one pixel at 250px; the difference was judged too small to carry over and is open to correction.

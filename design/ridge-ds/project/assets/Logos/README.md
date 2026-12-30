The mark of Halsen Utvikling, which is also the mark of Ridgelauncher. One shape, two inks.

| File | Ink | Where it is used |
|---|---|---|
| `ridge-mark-white.svg` | white, `#ffffff` | On `ground`, `surface` and `surface-raised` in `night`. This is the mark the launcher shows on its start screen and on its tile. |
| `ridge-mark-black.svg` | black, `#000000` | On `ground` and `surface` in `day`, and on an `inverse` fill in `night`. |
| `original/halsen-utvikling-mark-white.png` | white | The developer's original, 250 × 250 on a transparent background. Kept as the reference the vector files are checked against. Do not place it in a design. |
| `original/halsen-utvikling-mark-black.png` | black | As above. |

Each SVG carries its ink in the file, because a picture placed with `<img>` cannot take the colour of the text around it. Choose the file by the surface: white on dark, black on light. Where the mark is drawn inline instead, give it `ink`.

## The shape

The mark sits on a square of 216 units. It is a cross whose arms are 46 units wide, a 42-unit block in the upper left and the lower right corner of the cross, and a 40-unit open square in the middle. It has no curves, which is why it belongs in a system where every surface is square.

## Rules

- Keep one fifth of the mark's width clear on every side. The `rg-logo-plate` class does this.
- Do not show it smaller than 48px. Below that, write the name instead.
- White or black only. Never `signal`, never a state colour, never a tint.
- Never mirrored, rotated, outlined, stretched or given rounded corners. Mirroring changes which way it turns.
- One mark per screen. Beside the name it stands to the left, as in the `Logo` component.

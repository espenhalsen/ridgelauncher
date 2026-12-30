The launcher's unit: a square, framed field with a label, a title and one sentence, that opens one thing.

```html
<button class="rg-tile">
  <span class="rg-label"><span class="rg-mark"></span>Telefon</span>
  <span>
    <p class="rg-tile__title">Fullskjerm CarPlay</p>
    <p class="rg-tile__text">Telefonbildet i hele høyden.</p>
  </span>
</button>
```

Variants: `rg-tile--selected` (the tile the driver is in: full inversion), `rg-tile--live` (the one thing that is running right now, in `signal`; at most one per screen) and `rg-tile--waiting` (cannot be used yet: dashed frame, muted title, and the sentence says why). The consumer provides the label, the title and the sentence. A tile is never smaller than `tile-min-h` and always spans its column. Titles are one to three words.

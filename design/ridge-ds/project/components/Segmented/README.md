Choose one of two to four options; the chosen segment inverts. With two segments it is the system's on/off switch.

```html
<div class="rg-segmented" role="group" aria-label="Fullskjerm">
  <button aria-pressed="false">Av</button>
  <button aria-pressed="true">På</button>
</div>
```

There is no pill toggle in this system: a switch is two square segments with their words on them, so the state can be read without knowing which side means on. The consumer provides the segment words (one each) and sets `aria-pressed` on the chosen one.

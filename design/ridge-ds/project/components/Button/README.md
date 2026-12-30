The action button: square, `touch-min` high, inverse fill for the one primary action on a screen.

```html
<button class="rg-button">Start</button>
<button class="rg-button rg-button--outline">Avbryt</button>
<button class="rg-button rg-button--waiting" disabled>Fjern</button>
```

One primary button per screen; every other action is `rg-button--outline`. `rg-button--waiting` is an action that cannot be taken yet and always has a sentence beside it that says why. `rg-button--wide` makes it span its column. The consumer provides one or two words that say what happens. Never round the corners.

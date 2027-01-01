The chooser of language: a button with the flag of the language that holds and its two-letter code, and a list that opens upward from it with every language the launcher carries, each with its flag and its own name. The chosen one inverts, as every selection does.

```html
<div class="rg-language">
  <ul class="rg-language__list">
    <li><button aria-pressed="true"><span class="rg-flag">(flag)</span><span>English</span></button></li>
    <li><button aria-pressed="false"><span class="rg-flag">(flag)</span><span>Dansk</span></button></li>
    ...
  </ul>
  <button class="rg-language__button" aria-expanded="true" aria-label="Language"><span class="rg-flag">(flag)</span><span>EN</span></button>
</div>
```

The button is an outlined button, `touch-min` high and 112 wide: it stands at the foot of the rail in the car's large tile, on a line with the page's own buttons. The list opens upward because the button stands at the foot; it fades in and out in `dur-screen`, and a touch beside it closes it. Its cells are `lang-cell-w` wide and `touch-min` high, five to a column, the languages running down the first column and then the next, English first and the others by their own names. It never scrolls. As it is drawn it holds ten languages, which is what the launcher carries from version 1.0: there is room for five rows between the band the car writes in and the button, and for two columns in the tile.

A flag (`rg-flag`) is `flag-w` by `flag-h` in a frame one `border-width` wide, and never stands without the name or the code beside it: see Flags in the system's README. The flags are drawn from their own measures by `app/flags.py`, which also gives each as a drawing for a page (`python app/flags.py svg gb`); in the car they are one picture, a row of them, shown one at a time.

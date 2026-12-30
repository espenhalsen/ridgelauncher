The centre screen and its three zones: the car's status bar, the stage, and the car's climate bar.

```html
<div class="rg-screen">
  <div class="rg-screen__status"><span>Bilens statuslinje</span><span>16:26</span></div>
  <div class="rg-screen__stage">
    <div class="rg-phone rg-phone--full"><b>748 × 856</b><span>Telefonbildet</span></div>
  </div>
  <div class="rg-screen__climate"><span>Bilens klimalinje</span></div>
</div>
```

This is a layout reference, not something the launcher draws: the two bars belong to the car and the phone picture belongs to the phone. `rg-phone--stock` is the picture as the car ships (`phone-stock-h` high, starting at `phone-stock-y`); `rg-phone--full` is the target (`phone-full-h`, the whole stage). Everything the launcher itself shows goes inside `rg-screen__stage`.

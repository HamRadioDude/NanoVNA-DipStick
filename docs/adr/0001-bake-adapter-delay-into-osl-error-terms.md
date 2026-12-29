---
status: accepted
---

# Bake adapter delay into OSL error terms

DipStick offers **Adapter Compensation** as an optional calibration step rather than exposing a runtime **E-Delay** setting. Instead of storing a delay field and applying it per sweep point, we shift the reference plane directly inside the solved OSL error terms (`ES` and `ER`) by multiplying both by $e^{-j 4 \pi f \tau}$, and mark the calibration slot with `CALSTAT_ADAPTER` (`1 << 11`) in `properties_t._cal_status`.

## Considered Options

- **Runtime `_electrical_delay` field**: Already exists on H4 and F072, but `NANOVNA_F_V2`'s `properties_t` has no delay field, so using it would require a flash layout migration on F V2 and add per-point rotation work on every sweep.
- **Baking into `ES` and `ER` error terms (chosen)**: Exact for a lossless adapter ($E_D + \frac{E_R e^{-j\theta} \Gamma_{\text{DUT}}}{1 - E_S e^{-j\theta} \Gamma_{\text{DUT}}}$), zero sweep-time overhead, zero `properties_t` layout changes on any hardware target, and persisted automatically per calibration slot.

## Consequences

- `CALSTAT_ADAPTER` (`1 << 11`) in `_cal_status` tells the UI to display `CAL OK +A` so users know the calibration is only valid with that adapter attached.
- Because the delay is baked in, clearing or changing the adapter requires recalibrating (consistent with the existing guidance: redo calibration when you change cables or adapters).
- The underlying `edelay` shell command on H4/F072 remains independent and is unaffected by `CALSTAT_ADAPTER`.

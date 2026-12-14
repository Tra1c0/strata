# Pickup profiles

Profiles describe how the DI enhancer (FX 1) shapes a pickup: the electrical resonance of the pickup,
its output level, a few EQ bands, and dynamics. `sources/` describe the pickup you play, `targets/` the
sound you want. Format: see `tools/dimatch/profile.py` (the plugin reads the same JSON).

**Status**
- `draft` – built from published data and estimates, not from recordings. Treat as a starting point.
- `matched` – fitted by `tools/dimatch match` from DI recordings of the reference pickup.
- `calibrated` – measured from your own guitar (`sources/`).

Names are Strata's own. The `reference` field says which real pickup a profile is modelled on; brand
names belong to their owners. Strata contains no recordings of these pickups.

## Where the draft values come from

| Profile | Basis | Source |
|---|---|---|
| Passive ceramic / alnico (generic) | loaded PAF-type humbuckers resonate around 2–2.5 kHz with Q 2–2.5; high-output ceramic lower, alnico higher (estimated) | https://www.premierguitar.com/mod-garage-exploring-outlaw-pickup-parameters |
| Active (generic) | an onboard preamp removes cable loading, so the resonance is high and damped (estimated) | https://www.soundonsound.com/reviews/fishman-fluence |
| Modern Active C / A | dealer data for Fluence Modern voices (720 Hz ceramic, 630 Hz alnico) | https://zzounds.com/item--FSMPRFMH, https://long-mcquade.com/388920/Guitars/Guitar-Accessories-Parts-Tools/Fishman/Fluence-Modern-6-String-Alnico-Humbucker-Pickup-Black.htm |
| Classic Active (EMG 81) | resonance values disagree: 1.63 kHz (Wikipedia, unsourced), 2.25 kHz (dealer) | https://en.wikipedia.org/wiki/EMG_81 |
| Warm Active (EMG 57/66) | no published response data; estimated | – |
| Tight Ceramic (Bare Knuckle Aftermath) | 14.7 kOhm ceramic bridge, no resonance published | https://www.bareknucklepickups.co.uk/pickup/humbucker/aftermath |
| High Output Passive | DiMarzio tone guide B 5.5 / LM 5.5 / HM 6.5 / T 4.0 | https://www.dimarzio.com/pickups/high-power/d-activator-bridge |
| Bright High Output | Nazgul bridge 13.6 kOhm ceramic; resonant peak 4.75 kHz (dealer) | https://www.seymourduncan.com/single-product/nazgul, https://www.guitarcenter.com/Seymour-Duncan/Nazgul-Bridge-Pickup-6-String-Black.gc |

Every value not covered by a source above is an estimate and will be replaced by `matched` profiles
once reference DI recordings are analysed.

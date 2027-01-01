## Starting from version 0.6

Release naming convention established: animal codenames are assigned according to an empirical Elo-to-body-mass curve. The current fit (mass in kg) is:

  ```python
  def kg_mass(rating):
      return 1.12880786e-45 * rating**14.37247523
  ```

  The coefficients were obtained by fitting animal mass ranges to existing release names (Ant, Bee, Kestrel, Fox), minimizing the sum of squared logarithmic relative errors:

  `E = sum[ln(f(R_i)/m_i)^2]`

  where \(R_i\) is the approximate release rating and \(m_i\) is the corresponding animal mass in kg.

  The model provides a consistent basis for future release names while leaving room for growth (reaching blue whale mass range at ~3000-3200 rating).
  The inital mass ranges were deliberately chosen to be very wide to allow the model to estabilish without large losses:
  
  |Animal|Mass for regression|Rating for regression|
  |---|---|---|
  |Fox|3.5 \- 7 kg|1540|
  |Kestrel|160 \- 273 g|1174|
  |Bee|80 \- 300 mg|761|
  |Ant|0.035 \- 5.4 mg|550|

  ## Before v0.6
  Before v0.6, release names followed a simple qualitative rule: stronger engines received heavier animal codenames, but no explicit rating-to-mass relationship was defined.
  During the development of v0.5, it has been observed that existing names fit exponential model `mass ~ 2500^((elo - 860)/400) * mass of ant` fairly well (860 being approximated rating of v0.2 Ant). However, this relation was spurious, based on incorrect (too high due to more generous time controls than these used for measuring v0.5's strength) rating approximations. The Fox was chosen to be a name for v0.5 somewhat arbitrarily due to (at the time) apparent little difference in strength (v0.4's ~1400 vs 0.5 1540 rating). The actual difference turned out to be greater (1174 vs 1540) in new [standardized tournament](Strength%20testing%20results.md).

  Quote from redacted v0.5 changelog:
 > Candidate logic for release name proposed: animal names with more heavy animals representing stronger engine. Fixed rating increase should correspond to fixed multiplier for animal's mass (like +400 rating -> x2500 mass. The current release names can be considered somewhat fitting to exponential curve, but mass multiplier still needs tweaking).
\# Grid-Tied Solar Power Inverter (ESP32 Firmware and Hardware Archive)



> \*\*Project date:\*\* January 2024 (University of Twente, EEMCS Group 12)

> \*\*Archived to GitHub:\*\* December 2026 (extracted verbatim from the final report appendix; logic intentionally left unmodified)

> \*\*Target stack:\*\* ESP-WROOM-32, \*\*ESP32 Arduino Core 2.x\*\* (`ledcSetup` / `ledcAttachPin`), `Adafruit\_ADS1X15`



\## Overview \& Team Attribution

6-person undergraduate project building a solar-to-grid power stage: boost converter, MPPT controller, 18 kHz SPWM full H-bridge inverter (50 Hz AC) with LC filter ($f\_c = 1$ kHz), and grid zero-crossing phase alignment.



\- \*\*My contribution:\*\* Co-designed and built the boost converter and MPPT subsystem, designed the voltage/current sensing front-end (100 kΩ / 10 kΩ divider, 0.1 Ω shunt + INA286AID + ADS1115 ADC), soldered hardware, and integrated the subsystem with the inverter stage.

\- \*\*Note on code:\*\* `firmware/mppt.cpp` is the combined team firmware submitted in Appendix B of the Jan 2024 report. Only PDF copy-paste formatting artifacts (extra spaces, dropped underscores, page numbers, curly quotes, Unicode minus signs) were cleaned up.



\## Key Measured Results

\- \*\*Boost converter efficiency:\*\* 84.90% → \*\*97.45%\*\* (after upgrading 680 µH inductor from 8.29 Ω to 236 mΩ ESR)

\- \*\*Average MPPT efficiency:\*\* \*\*91.2%\*\* (2.6 s/W tracking speed)

\- \*\*Sensing error vs. Agilent 34410A DMM:\*\* \*\*1.51%\*\* voltage / \*\*4.3%\*\* current

\- \*\*Total system efficiency:\*\* \*\*73.9%\*\* (including ESP32 supply)



!\[System Block Diagram](hardware/system\_block\_diagram.png)

!\[MPPT Sensing Schematic](hardware/mppt\_sensing\_schematic.png)

!\[Differential Inverter Output](docs/scope\_output\_50hz.png)



\## Known Issues \& What I Would Fix Today

\*(Kept unmodified in the archive; documented here from a retrospective review.)\*

\- \*\*Blocking work inside ISR:\*\* `adapt\_phase()` runs inside `IRAM\_ATTR isr()` and executes blocking `while` loops, `analogRead()`, `millis()`, and `ledcWrite()` for over 20 ms—risking watchdog resets and contributing to the unloaded-boost issue during grid tie-in. Move phase capture/sync to a FreeRTOS task or hardware timer/comparator trigger.

\- \*\*Buffer/init hazards in `adapt\_phase()`:\*\* `channel1\[count++]` has no bounds check against `channel1\[200]`, `sum / count` lacks a zero guard, and `previous` is uninitialized on the first loop pass.

\- \*\*MPPT scheduling \& clamping bugs:\*\* In `loop()`, the `else if` condition overlaps the preceding `if` (`BoostedVoltage < desiredvoltage`), so MPPT only runs when `ModulusPWM >= 236`; `notstarted` is never cleared, resetting PWM duty every 500 ms; `increaseVol()`/`decreaseVol()` check `0..255` \*before\* stepping by `±3`.

\- \*\*Arithmetic \& precision:\*\* `27491 / 2491` performs integer division (`11` instead of `11.036...`), Incremental Conductance uses exact floating-point equality (`==`) without a deadband or zero-voltage guard, and `ctr`/`ctr2` lack `volatile`.

\- \*\*Unused declarations \& Core 2.x API:\*\* `pPhaseSignal`, `channel2`, `tc1`/`tc2`, and `difference` are unused; `ledcSetup()`/`ledcAttachPin()` were replaced in ESP32 Arduino Core 3.x.


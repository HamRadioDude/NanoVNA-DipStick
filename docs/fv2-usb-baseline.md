# F V2 Rev.C: readings before and after the 72 MHz change

One unit (Rev.C, LCD 008000), one 50 ohm dummy load on PORT 1, Multi-band Scan: best SWR in each band and
its frequency (MHz). V0.17 used the calibrations made under V0.17. Flashing stock 0.5.0 between the two overwrote calibration slots 0-2
(stock's program runs to 0x08042520), so the test build's HF and VHF/UHF readings are on fresh calibrations made
at 72 MHz; 33cm still used the old V0.17 calibration in slot 4.

| Band  | V0.17 (84 MHz, 5 samples a cycle) | fv2-usb test build (72 MHz, 4 samples a cycle) |
|-------|-----------------------------------|------------------------------------------------|
| 160m  | 1.02 @ 1.968    | 1.04 @ 1.912 |
| 80m   | 1.01 @ 3.830    | 1.01 @ 3.670 |
| 60m   | 1.00 @ 5.341    | 1.01 @ 5.378 |
| 40m   | 1.01 @ 7.192    | 1.00 @ 7.006 |
| 30m   | 1.00 @ 10.139   | 1.00 @ 10.129 |
| 20m   | 1.00 @ 14.266   | 1.00 @ 14.266 |
| 17m   | 1.00 @ 18.068   | 1.00 @ 18.142 |
| 15m   | 1.00 @ 21.225   | 1.00 @ 21.207 |
| 12m   | 1.00 @ 24.954   | 1.00 @ 24.974 |
| 10m   | 1.00 @ 29.224   | 1.00 @ 29.394 |
| 6m    | 1.00 @ 53.280   | 1.00 @ 50.320 |
| 2m    | 1.02 @ 147.36   | 1.00 @ 147.28 |
| 1.25m | 1.03 @ 222.90   | 1.00 @ 224.34 |
| 70cm  | 1.06 @ 421.20   | 1.00 @ 428.40 |
| 33cm  | 1.09 @ 916.56   | 1.08 @ 925.92 (old 84 MHz cal, slot 4) |
| 23cm  | 1.00 @ 1279.60  | 1.00 @ 1243.60 |
| Open port | HIGH on all 16 bands | HIGH on all 16 bands |

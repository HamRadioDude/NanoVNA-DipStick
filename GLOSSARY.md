# NanoVNA DipStick

DipStick is an amateur radio antenna analyzer firmware for NanoVNA hardware (H4, 2.8" H Lite, and F V2). It provides guided calibration, SWR/impedance measurement, and diagnostics without requiring complex VNA configuration.

## Language

**Adapter**:
A short connector adapter attached between the calibrated PORT 1 connector and the antenna or load under test (for example, SMA-to-BNC or SMA-to-N). Contrasted with a **Cable**, which is a longer coax feedline.
_Avoid_: Pigtail, jumper, coax (when referring to a short connector adapter)

**Adapter Compensation**:
An optional calibration step that measures the electrical length of an open-ended **Adapter** and shifts the calibration reference plane to its far end.
_Avoid_: E-Delay menu, adapter delay setting

**Cable**:
A coax feedline analyzed for loss, characteristic impedance, velocity factor, and delay (for example, by Cable Check). Distinct from an **Adapter**, which is short enough to compensate via **Adapter Compensation** rather than calibrating at its far end.
_Avoid_: Adapter

**E-Delay**:
The raw picosecond electrical-delay parameter (`_electrical_delay` / `edelay` shell command) in the underlying NanoVNA-D firmware. Kept distinct from **Adapter Compensation**, which is DipStick's user-facing calibration workflow.
_Avoid_: Adapter Compensation (when referring to the raw shell command)

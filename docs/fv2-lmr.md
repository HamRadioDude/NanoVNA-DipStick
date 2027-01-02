# F V2 Rev.D range storage

Build from the repository root with `make -B -C NANOVNA_F_V2 LMR=1`. The
option is off by default. This is a Rev.D-only build option. The Rev.D image uses the Rev.C size policy with
the hardware, RF and pixel loops at -O2. The board check refuses other maps.

Run `bash tools/sim/fv2_lmr.sh` from a Linux checkout for the ASan/UBSan
test. It maps an anonymous bank at the firmware's flash addresses and
simulates erase, programming and power loss. It does not access a device.

The two 2 KiB sectors at 0x0808D000 and 0x0808D800 follow DipStick 2.0's
settings, results and six calibration slots. They hold alternating copies
of the named band list. Each copy has a version, address, generation, size,
CRC-32 and last-written commit word. Boot checks both, ignores incomplete
or damaged copies, and takes the newest intact generation. Unknown committed
versions lock the pair against writes. If neither copy is valid the list
starts empty. No boot-time conversion writes to a legacy slot. No changes to
the bootloader, application boundary, stock settings or update drive.

## Custom Bands

Open Antenna Check, BANDS, Custom Bands. PAGE switches between two pages
of eight slots. Choose a row, tap Name and type up to ten characters.
Enter start, stop and an optional target using kHz or MHz. The hardware
range is 50 kHz to 3 GHz with a minimum span of 10 kHz. A blank target
defaults to the midpoint. SAVE selects the exact sweep and opens the
calibration picker when no calibration covers it. Reopen a row to edit,
rename or delete it. Deletion needs a second tap.

Tune starts at the target. SWR, Smith, R + jX, Loss / Gain and Filter Check
use the selected sweep. Choke Check and Multi-band Scan retain their own
groups. The legacy Custom range is still separate. Named selections use
power-on code 30. Saved Results retain the 2.0 Custom code and frequency
pair so a later rename or deletion cannot relabel a saved result.

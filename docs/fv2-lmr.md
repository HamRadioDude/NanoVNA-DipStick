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

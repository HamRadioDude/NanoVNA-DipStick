// When Lite starts sweeping again after a PC program paused it (issue #174). Included by main.c
// (Lite only) and by tools/sim/dtl_sim.c, which tests it with Lite's screens.
//
// Lite has no RESUME key, and a PC program's `scan`, `freq` or `pause` left its screens waiting
// for a sweep that never came. Stock starts sweeping again only on the console's `resume`. Lite
// also starts it once the PC program is done with the unit, and keeps the pause for as long as
// the program may still read it:
// - after `scan`: when no console command has come for DTL_HOST_IDLE_MS. Programs (NanoVNA-Saver
//   among them) read `frequencies` and `data` after a `scan`, and those must still give the
//   scan's points; the commands of one sweep come within milliseconds of each other.
// - after `pause` or `freq`: as stock, on `resume`, or when the program lets go of the port: it
//   closes it (DTR drops), or USB is unplugged or suspended (dtl_host_gone, set by usbcfg.c). A
//   program that pauses, or sets a CW frequency, may wait as long as it likes between commands.
// A key or a touch on the unit starts it again after any of these (dtl_ui.c).
#define DTL_HOST_IDLE_MS 5000
volatile uint8_t dtl_host_pause;            // DTL_HOST_SCAN or DTL_HOST_HOLD: who paused sweeping
volatile bool dtl_host_gone;                // the PC let go of the port while paused
static volatile bool dtl_host_busy;         // a console command is running
static volatile systime_t dtl_host_time;    // when the last console command began or ended

// A console command begins (true) or has ended (false)
static void dtl_host_command(bool begin)
{
  dtl_host_busy = begin;
  dtl_host_time = chVTGetSystemTimeX();
}

// `scan`, `freq` or `pause` has paused sweeping
static void dtl_host_paused(uint8_t kind)
{
  dtl_host_gone = false;                    // a port closed before this command does not count
  if (dtl_host_pause < kind) dtl_host_pause = kind;  // a `scan` after `pause` keeps the pause
}

// The sweep thread asks, while sweeping is paused: is the PC program done with it?
bool dtl_host_done(void)
{
  uint8_t p = dtl_host_pause;
  if (p && dtl_host_gone) return true;
  return p == DTL_HOST_SCAN && !dtl_host_busy &&
         chVTTimeElapsedSinceX(dtl_host_time) >= MS2ST(DTL_HOST_IDLE_MS);
}

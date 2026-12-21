/*
 * DipStick for the LiteVNA 64: how the calibration wizard names the port.
 * Included by vna_modules/dt_screens.c (DT_HOST_PORT_ARROW).
 * Says which port without pointing: the screen can be used either way up.
 * GPL v3 or later, like DipStick.
 */
static void port_arrow(void) {
  dt_text(DT_W / 2, 26, &dt_font_big, T->accent_text, DT_CENTER, "PORT 1");
  dt_text(DT_W / 2, 54, &dt_font_small, T->muted, DT_CENTER, "S11 " MDOT " PORT 2 is not used here");
}
#ifdef DT_S21
// The THRU step (DipStick 2.0): both ports, joined by a cable. In words, for the same reason.
static void thru_arrow(void) {
  dt_text(DT_W / 2, 26, &dt_font_big, T->accent_text, DT_CENTER, "PORT 1 + PORT 2");
  dt_text(DT_W / 2, 54, &dt_font_small, T->muted, DT_CENTER, "joined by a short cable");
}
#endif
#define DT_PORT1_HINT "Screw the OPEN onto PORT 1. Finger-tight is enough."

/*
 * DipStick for the LiteVNA 64: the calibration wizard's picture of the ports.
 * The top of the unit as it is built, held upright: a raised corner on each side with a slanted flank, the two
 * SMA connectors in the recess between them (PORT 2 left, PORT 1 right). The port to use is solid and named
 * large, the other one only an outline. Included by vna_modules/dt_screens.c (DT_HOST_PORT_ARROW).
 * The slanted edges, the rounded corners and the cable are drawn with dt_aapath() (smooth, shaded edges);
 * their points are in quarter pixels and symmetric about the middle.
 * Also drawn on the screens where a part is connected before the measurement (Filter Check, Cable Check,
 * Coax Test): port_picture(top, kind), where room is left. GPL v3 or later, like DipStick.
 */
#define PP_FLOOR  34                  /* the recess floor, the connectors stand on it */
#define PP_X1     79                  /* PORT 2, PORT 1 at DT_W - PP_X1: symmetric about the middle */

static const int16_t pp_outline[] = {
  -24, 36, 138, 36, 141, 36, 145, 37, 148, 39, 151, 41,
  154, 44, 156, 47, 196, 129, 198, 132, 201, 135, 204, 137,
  207, 139, 211, 140, 214, 140, 1066, 140, 1069, 140, 1073, 139,
  1076, 137, 1079, 135, 1082, 132, 1084, 129, 1124, 47, 1126, 44,
  1129, 41, 1132, 39, 1135, 37, 1139, 36, 1142, 36, 1304, 36,
};
#define PP_OUTLINE_N 30

static const int16_t pp_cable[] = {
  316, 64, 317, 60, 321, 56, 326, 53, 334, 49, 344, 46,
  355, 43, 369, 41, 383, 38, 400, 36, 417, 34, 436, 32,
  456, 30, 477, 28, 499, 27, 521, 26, 544, 25, 568, 24,
  592, 24, 616, 24, 640, 24, 664, 24, 688, 24, 712, 24,
  736, 25, 759, 26, 781, 27, 803, 28, 824, 30, 844, 32,
  863, 34, 880, 36, 897, 38, 911, 41, 925, 43, 936, 46,
  946, 49, 954, 53, 959, 56, 963, 60, 964, 64,
};
#define PP_CABLE_N 41
#define PP_CABLE_L 15                 /* the cable up to the coil: points 0..14 */
#define PP_CABLE_R 26                 /* and from the coil on: points 26..40 */

/* The choke: four humps hanging in the arch between the two halves of the cable */
static const int16_t pp_coil[] = {
  500, 27, 509, 38, 518, 47, 526, 53, 535, 55, 544, 53,
  552, 47, 561, 38, 570, 27, 579, 38, 588, 47, 596, 53,
  605, 55, 614, 53, 622, 47, 631, 38, 640, 27, 649, 38,
  658, 47, 666, 53, 675, 55, 684, 53, 692, 47, 701, 38,
  710, 27, 719, 38, 728, 47, 736, 53, 745, 55, 754, 53,
  762, 47, 771, 38, 780, 27,
};
#define PP_COIL_N 33


#ifndef PP_TABLES_ONLY
/* The shaded shapes (panel fill, the outline, the cable, the coil) are baked from the tables above into
   dt_port_runs.h by gen_port_runs.c: shapes as runs of pixels with one coverage each, drawn by dt_aaruns() without
   any computing of edges. Change a table: run the program again. */
#include "dt_port_runs.h"
/* One SMA connector standing on the recess floor: hex nut, then the threaded barrel with its rounded end */
static void pp_sma(int cx, int oy, int on) {
  int y = oy + PP_FLOOR;
  if (on) {
    dt_rect(cx - 11, y - 7, 22, 7, T->accent);                    /* the nut */
    dt_vline(cx - 4, y - 7, 7, 1, T->panel); dt_vline(cx + 3, y - 7, 7, 1, T->panel);   /* its flats */
    dt_rect(cx - 7, y - 17, 14, 10, T->accent);                   /* the barrel */
    dt_rect(cx - 5, y - 19, 10, 2, T->accent);                    /* the rounded end */
    for (int i = 0; i < 3; i++) dt_hline(cx - 7, y - 10 - 3 * i, 14, 1, T->panel);      /* the thread */
  } else {
    dt_frame(cx - 11, y - 7, 22, 7, 1, T->border);
    dt_frame(cx - 7, y - 17, 14, 11, 1, T->border);
    dt_hline(cx - 5, y - 19, 10, 1, T->border);
  }
}
/* The picture, 92 pixels tall, its top at layout row oy. kind 0: PORT 1 only, 1: both ports joined by a cable,
   2: both ports with a part (the filter) between them. At oy = 0 it sits over the calibration header, which
   draws its own line under it; anywhere else it has a bottom edge of its own. */
enum { PP_ONE = 0, PP_THRU = 1, PP_PART = 2, PP_DUT = 3, PP_CHOKE = 4 };   /* DUT: a box PART, CHOKE: a coil */
static void pp_draw(int oy, int kind) {
  int bot = oy ? oy + 88 : 92;
  dt_aaruns(oy ? &pp_t_fill88 : &pp_t_fill92, 0, oy, T->panel);   /* the recess and what is below it, cut off at bot */
  dt_aaruns(&pp_t_outline, 0, oy, T->border);                     /* 2 px wide */
  if (oy) dt_hline(0, bot - 1, DT_W, 2, T->border);
  pp_sma(PP_X1, oy, kind != PP_ONE ? 1 : 0);
  pp_sma(DT_W - PP_X1, oy, 1);
  if (kind == PP_ONE) {
    dt_text(PP_X1, oy + PP_FLOOR + 5, &dt_font_small, T->muted, DT_CENTER, "PORT 2");
    dt_text(PP_X1, oy + PP_FLOOR + 19, &dt_font_small, T->muted, DT_CENTER, "not used");
    dt_text(DT_W - PP_X1, oy + PP_FLOOR + 3, &dt_font_big, T->accent_text, DT_CENTER, "PORT 1");
    dt_text(DT_W - PP_X1, oy + PP_FLOOR + 27, &dt_font_small, T->muted, DT_CENTER, "S11");
  } else {
    if (kind == PP_CHOKE) {                                       /* wire from each center pin to the coil in the middle */
      dt_aaruns(&pp_t_cable_l, 0, oy, T->accent);
      dt_aaruns(&pp_t_cable_r, 0, oy, T->accent);
      dt_aaruns(&pp_t_coil, 0, oy, T->accent);
    } else
    dt_aaruns(&pp_t_cable, 0, oy, T->accent);             /* leaves each connector straight up and arches over */
    dt_text(PP_X1, oy + PP_FLOOR + 5, &dt_font_big, T->accent_text, DT_CENTER, "PORT 2");
    dt_text(DT_W - PP_X1, oy + PP_FLOOR + 5, &dt_font_big, T->accent_text, DT_CENTER, "PORT 1");
    if (kind == PP_THRU)
      dt_text(DT_W / 2, oy + PP_FLOOR + 29, &dt_font_small, T->muted, DT_CENTER, "joined by a short cable");
    else if (kind == PP_CHOKE)
      dt_text(DT_W / 2, oy + PP_FLOOR + 29, &dt_font_small, T->muted, DT_CENTER, "choke shield to center pins");
    else {                                                        /* the part sits in the cable's arch */
      dt_rect(DT_W / 2 - 28, oy + 1, 56, 17, T->bg);
      dt_frame(DT_W / 2 - 28, oy + 1, 56, 17, 2, T->accent);
      dt_text(DT_W / 2, oy + 3, &dt_font_small, T->accent_text, DT_CENTER, kind == PP_DUT ? "PART" : "FILTER");
    }
  }
}
#define DT_PORT_PICTURE 1             /* dt_screens.c may draw port_picture() on the screens that connect a part */
static void port_picture(int oy, int kind) { pp_draw(oy, kind); }
static void port_arrow(void) { pp_draw(0, PP_ONE); }
#ifdef DT_S21
static void thru_arrow(void) { pp_draw(0, PP_THRU); }
#endif
#define DT_PORT1_HINT "Screw the OPEN onto PORT 1, the solid connector on the right. Finger-tight is enough."
#endif /* PP_TABLES_ONLY */

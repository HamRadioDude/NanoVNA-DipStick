// SPDX-License-Identifier: GPL-3.0-or-later
// Host test. The real menu and renderer run with a simulated interrupt queue.
#include <assert.h>
#include <stdbool.h>
#ifndef JM_HW32
#error Compile all test files with -DJM_HW32
#endif
#define DT_DEBUG
#include "jm32.h"
static JmQueue jm_queue;
static int take_steps(bool all) { return jm_take(&jm_queue, all); }
static bool frame_ok = true;
static bool jm_frame_ready(void) { return frame_ok; }
#define JM_MENU_TEST
#include "../tools/sim/dt_sim.c"
#undef main
#include "dt_fonts.h"
static void show_trim(const char *name) {
  dt_render();
  assert(!dt_gfx_overflow());
#ifdef JM_PREVIEW
  FILE *fp=fopen(name,"wb");
  assert(fp);
  fprintf(fp,"P6\n%d %d\n255\n",SIM_DW,SIM_DH);
  fwrite(fb,1,sizeof fb,fp);
  fclose(fp);
#else
  (void)name;
#endif
}

static void test_trim(void) {
  DT_CFG_FLAGS &= ~DT_FLAG_METRES;
  U.cx_len10=100;
  DT_CFG_FLAGS &= ~DT_FLAG_ROT_ALT;
  last_button=0;
  jm_queue.steps=0;
  slots[0]._reserved=0; slots[0]._cal_status=CALSTAT_APPLY;
  slots[0]._cal_frequency0=1500000; slots[0]._cal_frequency1=31000000;
  slot_used[0]=true;
  dt_go(V_MENU,M_TRIM);
  show_trim("main.ppm");
  assert(M_TRIM==3 && M.n_items==10 && !strcmp(M.items[3].label,"Antenna Trim"));
  dt_touch(DT_STATUS_H+3*DT_MENU_ROW_H+10,LCD_HEIGHT-1-30);
  assert(U.view==V_CHECK && U.trim_page && !U.antenna);
  show_trim("start.ppm");
  assert(!strcmp(M.keys[4],"ANTENNA") && !strcmp(M.keys[3],"M"));
  dt_touch(DT_KEYS_Y+10,LCD_HEIGHT-1-224);
  assert(U.view==V_ANTENNA);
  dt_move(1);
  show_trim("antenna.ppm");
  dt_select();
  assert(U.antenna==JM_DIPOLE && U.view==V_CHECK && U.trim_page);
  dt_touch(DT_KEYS_Y+10,LCD_HEIGHT-1-96);
  assert(U.view==V_KEYPAD && U.kp_target==2);
  strcpy(U.kp,"9999999999");
  dt_key(3);
  assert(U.view==V_KEYPAD && U.kp_err);
  strcpy(U.kp,"33");
  U.kp_err=NULL;
  show_trim("keys.ppm");
  dt_select();
  assert(U.view==V_CHECK && U.trim_page && fabsf(U.wire_m-10.0584f)<0.0001f);
  show_trim("length.ppm");
  frequency0=13800000; frequency1=14600000; dt_target_freq=14200000;
  sweep_points=101;
  for (int i=0;i<sweep_points;i++) {
    float v=(i-25)*0.022f;
    float swr=1.25f+v*v;
    measured[0][i][0]=(swr-1)/(swr+1);
    measured[0][i][1]=0;
  }
  U.res.f_dip=14000000; U.res.flags=DTM_VALID; U.have=true;
  current_props._reserved=0; cal_status=CALSTAT_APPLY; dt_band=5;
  dt_go(V_CHECK,0);
  show_trim("check.ppm");
  assert(M.trim_action && !strcmp(M.trim_action,"SHORTEN 2.8 in per leg"));
  dt_touch(DT_CHECK_TARGET_Y+8,LCD_HEIGHT-1-50);
  assert(U.view==V_KEYPAD && U.kp_target==1);
  strcpy(U.kp,"14.2"); dt_key(3);
  assert(U.view==V_CHECK && U.trim_page && dt_target_freq==14200000);
  dt_key(4); dt_key(0);
  assert(U.trim_page && U.wire_m>10);
  dt_key(1); assert(U.view==V_GROUPS); dt_back();
  assert(U.view==V_CHECK && U.trim_page);
  dt_touch(DT_KEYS_Y+10,LCD_HEIGHT-1-160);
  show_trim("metric.ppm");
  assert(!strcmp(M.keys[3],"FT"));
  dt_key(0); assert(U.view==V_MENU && U.sel==M_TRIM && !U.trim_page);
  dt_go(V_SETTINGS,S_UNITS); show_trim("settings.ppm");
  assert(!strcmp(M.items[S_UNITS].value,"Metres"));
  dt_go(V_CABLE,0); dt_build_model(); assert(!M.cab_feet);
  dt_go(V_COAXT,0); dt_build_model(); assert(!strcmp(M.cx_unit,"m"));

  assert(jm_metric() && U.cx_len10==30);
  dt_go(V_CHECK,0); dt_build_model();
  assert(M.trim_action && !strcmp(M.trim_action,"SHORTEN 7.1 cm per leg"));
  U.antenna=JM_V; U.res.f_dip=14400000; dt_build_model();
  assert(M.trim_action && !strcmp(M.trim_action,"LENGTHEN 7.1 cm per leg"));
  U.antenna=JM_EFHW; dt_build_model();
  assert(M.trim_action && !strcmp(M.trim_action,"LENGTHEN 14.2 cm wire total"));
  U.antenna=JM_VERTICAL; dt_build_model(); assert(!M.trim_action);
  U.trim_page=true; dt_key(2); dt_key(1);
  assert(U.wire_m==0);
  dt_go(V_CHECK,0); dt_build_model();
  assert(M.trim_action && !strcmp(M.trim_action,"LENGTHEN 7.0 cm on radiator"));
  show_trim("vertical.ppm");
  for (int type=JM_LOOP; type<=JM_QUAD; type++) {
    dt_key(4);
    U.sel=type;
    show_trim("types.ppm");
    dt_select();
    assert(U.antenna==type && !U.wire_m);
    U.res.f_dip=14000000;
    dt_build_model();
    assert(!strcmp(M.trim_action,"SHORTEN 30.8 cm loop total"));
    dt_key(2);
    show_trim("perimeter.ppm");
    assert(!strcmp(M.title,"PERIMETER"));
    strcpy(U.kp,"21.3"); dt_key(3);
    show_trim(type==JM_LOOP ? "loop.ppm" : type==JM_DELTA ? "delta.ppm" : "quad.ppm");
    assert(!strcmp(M.trim_action,"SHORTEN 30.0 cm loop total"));
    if (type==JM_DELTA) assert(!strcmp(M.trim_hint,"Est. 10.0 cm per side if equal"));
    if (type==JM_QUAD) assert(!strcmp(M.trim_hint,"Est. 7.5 cm per side if equal"));
    if (type==JM_LOOP) assert(!strstr(M.trim_hint,"per side"));
    dt_key(3); U.res.f_dip=14400000; dt_build_model();
    assert(!strcmp(M.trim_action,"LENGTHEN 11.8 in loop total"));
    dt_key(3);
  }
  for (int type=JM_DIPOLE;type<JM_TYPES;type++) {
    U.antenna=type; U.wire_m=0;
    dt_build_model();
    assert(M.trim_action && dt_text_width(&dt_font_body,M.trim_action)<=DT_W-30);
    assert(dt_text_width(&dt_font_small,M.trim_hint)<=DT_W-30);
    assert(!strcmp(M.length_label,jm_pair() ? "BOTH LEGS" : jm_loop() ? "PERIMETER" :
                   type==JM_VERTICAL ? "RADIATOR" : "WIRE LENGTH"));
  }
  U.antenna=JM_VERTICAL;
  for (int flag=1;flag<=DTM_OPEN;flag*=2) {
    if (!(flag & (DTM_DIP_ABOVE|DTM_DIP_BELOW|DTM_OPEN|DTM_FLAT))) continue;
    U.res.flags=DTM_VALID|flag; dt_build_model(); assert(!M.trim_action);
  }
  U.res.flags=DTM_VALID;
  current_props._reserved=DT_CAL_STARTER; dt_build_model(); assert(!M.trim_action);
  current_props._reserved=0; cal_status=0; dt_build_model(); assert(!M.trim_action);
  cal_status=CALSTAT_APPLY; U.res.f_dip=frequency0; dt_build_model(); assert(!M.trim_action);
  U.res.f_dip=dt_target_freq; dt_build_model(); assert(!M.trim_action);
  U.res.f_dip=14400000; U.antenna=JM_OFF; dt_build_model(); assert(!M.trim_action);
  assert(M.trim_status);
  dt_key(4); dt_move(1); dt_select(); dt_key(2);
  strcpy(U.kp,"1005.84"); dt_key(2);
  assert(fabsf(U.wire_m-10.0584f)<0.0001f);
  dt_key(2); dt_key(0); assert(U.view==V_CHECK && U.wire_m>10);
  dt_key(4); dt_move(1); dt_select(); assert(U.antenna==JM_VERTICAL && !U.wire_m);
  dt_go(V_CHECK,0); dt_target_freq=13700000; dt_build_model(); assert(!M.trim_action);
  frequency0=12000000; dt_target_freq=12500000; dt_build_model(); assert(!M.trim_action);
  dt_target_freq=14200000; frame_ok=false; dt_build_model(); assert(!M.trim_action);
  frame_ok=true;
  dt_back(); dt_go(V_SETTINGS,S_UNITS); dt_select(); assert(!jm_metric());
  dt_go(V_CHECK,0); dt_build_model(); assert(!M.trim_type && !strcmp(M.keys[4],"SAVE"));
  puts("Trim, calibration, unit conversion and keypad checks passed");
}
int main(void) {
  dt_ui_start();
  U.active = true;
  const int views[] = {V_MENU, V_SETTINGS, V_ANTENNA, V_ADV, V_GROUPS, V_BANDS, V_CAL_SETUP};
  int cases = 0;
  for (unsigned i=0; i<sizeof views/sizeof *views; ++i) {
    U.view=views[i];
    int n=dt_list_len();
    assert(n>0);
    for (int flags=0;flags<4;++flags) {
      DT_CFG_FLAGS &= ~(DT_FLAG_ROT_ALT | DT_FLAG_JOG_REV);
      if (flags&1) DT_CFG_FLAGS |= DT_FLAG_ROT_ALT;
      if (flags&2) DT_CFG_FLAGS |= DT_FLAG_JOG_REV;
      for (int count=-8;count<=8;++count) {
        if (!count) continue;
        int start = count>0 ? n-1 : 0;
        U.sel=start;
        U.dirty=false;
        jm_queue.steps=count;
        assert(jm_navigation_pending());
        operation_requested=OP_LEVER;
        int before=dt_dbg_renders;
        dt_ui_input();
        int delta=(flags==1 || flags==2) ? -count : count;
        assert(U.sel==((start+delta)%n+n)%n);
        assert(dt_dbg_renders==before+1 && !jm_queue.steps);
        ++cases;
      }
    }
  }
  U.view=V_CHART;
  U.have=true;
  sweep_points=101;
  frequency0=14000000;
  frequency1=14350000;
  for (int i=0;i<101;++i) {
    measured[0][i][0] = 0.72f * sinf(i*0.15f);
    measured[0][i][1] = 0.34f * cosf(i*0.2f);
  }
  static unsigned char reference[sizeof fb];
  int charts=0;
  const int starts[]={0, 2, 50, DT_CHART_MAX-3, DT_CHART_MAX-1};
  for(int chart=0; chart<DT_CHART_COUNT; ++chart) {
    U.chart=chart;
    for(int flags=0; flags<4; ++flags) {
      DT_CFG_FLAGS &= ~(DT_FLAG_ROT_ALT | DT_FLAG_JOG_REV);
      if(flags&1) DT_CFG_FLAGS |= DT_FLAG_ROT_ALT;
      if(flags&2) DT_CFG_FLAGS |= DT_FLAG_JOG_REV;
      for(unsigned j=0; j<sizeof starts/sizeof *starts; ++j) {
        for(int count=-8; count<=8; ++count) {
          if(!count) continue;
          U.mk=starts[j];
          U.mk_set=1;
          if (chart==DT_CHART_SWR) dt_render();
          U.dirty=false;
          jm_queue.steps=count;
          operation_requested=OP_LEVER;
          int before=dt_dbg_renders;
          assert(jm_navigation_pending());
          dt_ui_input();
          int end=starts[j]+((flags==1 || flags==2) ? -count : count);
          if(end<0) end=0;
          if(end>=DT_CHART_MAX) end=DT_CHART_MAX-1;
          assert(U.mk_set && U.mk==end && M.mk==end);
          assert(M.chart_n==DT_CHART_MAX && M.mk_f==getFrequency(end));
          int unchanged=chart==DT_CHART_SWR && end==starts[j];
          assert(dt_dbg_renders==before+!unchanged && !jm_queue.steps);
          if (chart==DT_CHART_SWR) {
            sim_now+=15;
            jm_service_readout();
            assert(!jm_ui.readout_due);
            memcpy(reference,fb,sizeof fb);
            dt_render();
            assert(!memcmp(reference,fb,sizeof fb));
          }
          ++charts;
        }
      }
    }
  }
  printf("%u partial frames and 320 SWR pixel comparisons\n",jm_partial_frames);
  assert(jm_partial_frames>200);
  printf("%d chart batches passed, including limits and marker frequency\n",charts);
  U.chart=DT_CHART_SWR; U.mk=50; U.mk_set=1;
  DT_CFG_FLAGS &= ~(DT_FLAG_ROT_ALT | DT_FLAG_JOG_REV);
  dt_render();
  for(int i=0;i<160;++i) {
    sim_now+=4;
    jm_queue.steps=(i%40 < 20) ? 1 : -1;
    operation_requested=OP_LEVER;
    dt_ui_input();
    assert(!jm_queue.steps && M.mk==U.mk);
    assert(U.mk==(i%40 < 20 ? 51+i%40 : 89-i%40));
    assert(!jm_ui.readout_due || sim_now-jm_ui.readout_since < 60);
  }
  sim_now+=15;
  jm_service_readout();
  assert(!jm_ui.readout_due && U.mk==50);
  memcpy(reference,fb,sizeof fb);
  dt_render();
  assert(!memcmp(reference,fb,sizeof fb));
  puts("160 rapid turns with reversals and final readout passed");
  for (int dir=-1; dir<=1; dir+=2) {
    jm_queue.steps=dir*JM_QUEUE_LIMIT;
    operation_requested=OP_LEVER;
    dt_ui_input();
    sim_now+=15;
    jm_service_readout();
    assert(U.mk==(dir<0 ? 50-JM_QUEUE_LIMIT : 50));
    memcpy(reference,fb,sizeof fb);
    dt_render();
    assert(!memcmp(reference,fb,sizeof fb));
  }
  puts("Maximum forward/reverse queue frames match full renders");
  // Exercise the SAVE soft key through the real UI, including its view change.
  U.view=V_CHECK; U.have=true;
  dt_band=5;
  cal_status |= CALSTAT_APPLY;
  U.res.flags=DTM_VALID; U.res.swr=1.25f; U.res.f_dip=14100000;
  int writes=flash_writes;
  frame_ok=false;
  dt_key(4);
  assert(U.view==V_CHECK && flash_writes==writes);
  frame_ok=true;
  jm_write_failure=true;
  dt_key(4);
  assert(U.view==V_CHECK && flash_writes==writes);
  jm_write_failure=false;
  dt_key(4);
  assert(U.view==V_SAVED && flash_writes==writes+1 && dt_saved_count()==1);
  puts("SAVE rejects stale frames, stays on failure and opens list on success");
  U.view=V_TUNE; jm_queue.steps=3;
  assert(!jm_navigation_turn() && jm_queue.steps==3);
  U.view=V_MENU; last_button=1;
  assert(!jm_navigation_turn() && jm_queue.steps==3);
  printf("%d menu batches passed, one render each; tune and held-button guards passed\n",cases);
  test_trim();
}

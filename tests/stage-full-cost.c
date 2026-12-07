/* SPDX-License-Identifier: GPL-3.0-only
 * Actual firmware blit receipts, not physical-device timing. */
#include <stdint.h>
static uint64_t pixels;static uint32_t blits;
#define GFX_HOOK_TEXT(x0,y0,x1,y1,s,flags) ((void)0)
#define GFX_HOOK_BEGIN() ((void)0)
#define GFX_HOOK_PIXELS(n) ((void)0)
#define GFX_HOOK_BLIT(x,y,r0) (pixels+=(uint64_t)cv_w*(cv_end-((r0)<cv_top?cv_top:(r0))),blits++)
#include "../felucca/web/emu/felucca_web.c"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static void blocks(int n){for(int i=0;i<n;i++)web_render(128);}
static void reset(void){pixels=blits=0;}
static const char *const names[]={"SCOPE","TRACKS","LEVELS","MIXER","CLOCK","ARP","ARP 2","SCL","CHORD","ARP DANCE","CREW","BLOCK PARTY"};
static void receipt(int page,int size,const char *scenario){printf("%s,%d,%s,%u,%llu\n",names[page],size,scenario,blits,(unsigned long long)pixels);}
static uint32_t subway_clock_word(void)
{
 subway_publish();
 return BG_SNAPSHOT_LOAD(&subway_state)&(SUB_PHASE_MASK|SUB_RUNNING|SUB_SECTION|SUB_DROP);
}

static void phase_lifecycle(void)
{
 uint64_t phase;
 song.g[G_CLOCK]=0;
 events_block(32);
 song.g[G_BPM]=120;
 transport_req=1;events_block(32);
 assert(block_party_phase==((UINT64_C(32)<<30)/beat_samples()));
 phase=block_party_phase;
 song.g[G_BPM]=90;events_block(32);
 assert(block_party_phase==phase+((UINT64_C(32)<<30)/beat_samples()));
 transport_req=2;events_block(32);phase=block_party_phase;
 events_block(32);assert(!song.playing && block_party_phase==phase);

 song.g[G_CLOCK]=1;events_block(32);
 midi_clock_transport(0xfa,fm1_ms);events_block(32);
 assert(song.playing && !block_party_phase && subway_clock_word()==SUB_RUNNING);
 midi_clock_pulse(fm1_ms);
 fm1_ms+=22;midi_clock_pulse(fm1_ms);events_block(32);
 phase=block_party_phase;assert(phase==(UINT64_C(1)<<30)/24);
 uint32_t accepted=(uint32_t)(phase>>16);
 assert(subway_clock_word()==(SUB_RUNNING|accepted));
 events_block(32);assert(block_party_phase==phase);
 midi_clock_transport(0xfc,fm1_ms);events_block(32);
 assert(!song.playing && block_party_phase==phase && subway_clock_word()==accepted);
 midi_clock_transport(0xfb,fm1_ms);events_block(32);
 assert(song.playing && !chain.running && block_party_phase==phase);
 fm1_ms+=501;events_block(32);
 assert(!song.playing && block_party_phase==phase && subway_clock_word()==accepted);
 midi_clock_transport(0xfb,fm1_ms);events_block(32);
 assert(subway_clock_word()==(SUB_RUNNING|accepted));
 midi_clock_pulse(fm1_ms);
 fm1_ms+=22;midi_clock_pulse(fm1_ms);events_block(32);
 assert((subway_clock_word()&SUB_PHASE_MASK)>accepted);
 midi_clock_transport(0xfa,fm1_ms);events_block(32);
 assert(subway_clock_word()==SUB_RUNNING);
 song.g[G_CLOCK]=0;events_block(32);
 block_party_phase=phase;events_block(32);
 song.rec=1;cin_bars=1;transport_req=1;events_block(32);
 assert(seq_counting() && !song.playing && block_party_phase==phase);
 for(int q=0;q<20000 && !song.playing;q++)events_block(32);
 assert(song.playing && !seq_counting() && block_party_phase<phase);
 project_capture(&proj_scratch);
 assert(!project_restore_runtime(&proj_scratch));
 assert(!song.playing && !block_party_phase && !BG_SNAPSHOT_LOAD(&block_party_state) && !subway_clock_word());
 chain.config.count=2;
 chain.config.row[0]=(chain_row_t){{CHAIN_SILENT,CHAIN_SILENT,CHAIN_SILENT,CHAIN_SILENT,CHAIN_SILENT,CHAIN_SILENT},2};
 chain.config.row[1]=chain.config.row[0];
 chain.armed=1;seq_start();phase=0;
 for(int q=0;q<30000 && song.playing;q++){
  events_block(32);
  if(song.playing)phase+=(UINT64_C(32)<<30)/beat_samples();
  assert(block_party_phase==phase);
  if(q==100){
   assert(subway_clock_word()&SUB_SECTION);
   chain_queue_turn(1);
  }
 }
 assert(!song.playing && !chain.running && phase);
 puts("count-in, project replacement, silent-loop queued jump and terminal STOP phase PASS");
}
#ifndef BGIRL_STAGE_COST_LIBRARY
int main(int argc,char **argv){
 assert(argc==3);int page=atoi(argv[1]),size=atoi(argv[2]);assert(page>=0&&page<12&&size>=0&&size<2);
 web_nor_erase();web_boot();blocks(700);song.sel=0;
 if(page<3||page>=10){ui.home=1;ui_home_view=page==11?HV_BLOCK_PARTY:page==10?HV_CREW:page;}
 else{uint32_t p;for(p=0;p<NPAGES;p++)if(str_eq(PAGES[p].title,names[page]))break;assert(p<NPAGES);ui.home=0;ui.page=p;}
 page_entered();ui_prefs=(ui_prefs&~PREF_LARGE)|(size?PREF_LARGE:0);ui.force=1;blocks(2000);
 assert(!ui.menu&&!ui.layer);reset();blocks(350);receipt(page,size,"idle44800frames");
 seq_start();blocks(350);reset();blocks(350);receipt(page,size,"play44800frames");
 if(page==11){
  uint32_t paint=bp_graph_paints, max_paints=0, area=240*graph_h();
  for(int i=0;i<350;i++){
   uint32_t before=bp_graph_paints;
   reset();blocks(345);uint32_t count=bp_graph_paints-before;
   assert(count<=15 && pixels>=(uint64_t)count*area);
   if(count>max_paints)max_paints=count;
  }
  printf("scene,%d,height=%u,paints=%u,max~1s=%u,bytes/paint=%u\n",
         size,graph_h(),bp_graph_paints-paint,max_paints,2*area);
  seq_stop();paint=bp_graph_paints;blocks(350);
  assert(bp_graph_paints==paint+1);
  blocks(350);assert(bp_graph_paints==paint+1);
  ui.menu=1;ui.force=1;seq_start();blocks(350);assert(bp_graph_paints==paint+1);
  ui.menu=0;ui.force=1;blocks(1);
 }
 reset();for(int k=0;k<100;k++){web_enc(EN_K1,k%2?1:-1);blocks(1);}receipt(page,size,"knob100x128frames");assert(blits&&pixels);
 reset();for(int k=0;k<100;k++){web_enc(EN_ALGO,1);blocks(7);}receipt(page,size,"track100x896frames");assert(blits&&pixels);
 if(page==11)phase_lifecycle();
 return 0;
}

#endif

// SPDX-License-Identifier: AGPL-3.0-or-later
// On an emulated ESP32-S3: is the radio's filter (sdr/dsp_fast.c) the same as esp32-sdr-trx's plain one (sdr/dsp.c), bit for bit, and how
// many instructions does each take? Random sound, full-scale sound, every alignment, and the start of a run. Run by dsp_check.sh.
#include <string.h>
#include "dsp.h"
static void out(char c){*(volatile uint32_t*)0x60000000=c;} static void say(const char*s){while(*s)out(*s++);}
static void dec(uint32_t v){char b[11];int i=10;b[10]=0;do b[--i]='0'+v%10;while(v/=10);say(b+i);}
static inline uint32_t clk(void){uint32_t v;__asm__ volatile("rsr %0, ccount":"=a"(v));return v;}
unsigned dsp_unit_new(const dsp_config*,const uint32_t*,const uint32_t*,unsigned,unsigned,uint32_t,int,uint8_t*,void(*)(void));
volatile uint32_t dsp_scalar_only;            // dsp.c's own vector version, which is what the board ran before
static uint32_t bank[2][16384] __attribute__((aligned(16)));
static uint8_t o1[2048] __attribute__((aligned(16))),o2[2048] __attribute__((aligned(16)));
static uint32_t seed=1; static uint32_t dice(void){seed=seed*1664525+1013904223;return seed>>8;}
int main(void){
  dsp_config c={.r2=4,.format=0,.shift=4};
  int bad=0,tot=0;
  for(int t=0;t<24;t++){
    for(int i=0;i<16384;i++){uint32_t w=dice(); if(t%4==1)w=(dice()&1)?0x7FDFF:0x80200; if(t%4==2)w=(i>>(t/4+2)&1)?0x7FDFF:0x80200; bank[0][i]=w|(dice()<<20); bank[1][i]=dice();}
    unsigned first=dice()&16383,count=15360+dice()%900; uint32_t start=dice(); int hp=t!=3&&t!=7;
    memset(o1,0,2048);memset(o2,0,2048);
    unsigned a=dsp_unit(&c,bank[t&1],bank[!(t&1)],first,count,start,hp,o1,0),b=dsp_unit_new(&c,bank[t&1],bank[!(t&1)],first,count,start,hp,o2,0);
    if(a!=b)bad+=1000; for(int i=0;i<2048;i++)bad+=o1[i]!=o2[i]; tot+=a;
  }
  say("samples ");dec(tot);say(" differences_in_filter ");dec(bad);say("\n");
  uint32_t t0=clk();for(int i=0;i<10;i++)dsp_unit(&c,bank[0],bank[1],100,15370,0,1,o1,0);say("old/unit ");dec((clk()-t0)*25/10);
  t0=clk();for(int i=0;i<10;i++)dsp_unit_new(&c,bank[0],bank[1],100,15370,0,1,o2,0);say("\nnew/unit ");dec((clk()-t0)*25/10);say("\nEND\n");
  for(;;);
}

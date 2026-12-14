/* SPDX-License-Identifier: MPL-2.0 */
/* Native SDL2 CHOPPAH BOY application. */
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#include <SDL.h>
#include <choppah/engine/brk_context.h>
#include <choppah/engine/brk_fx.h>
#include <stdint.h>
#include <limits.h>
#include <ctype.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <time.h>

#define BLOCK 256u
#define MAX_FILES 512u
#define PATH_CAP 1024u
#define REC_RING_FRAMES 262144u
#define REC_RING_MASK (REC_RING_FRAMES-1u)
typedef struct { char path[PATH_CAP], name[256]; } sample_file_t;
static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_AudioDeviceID audio;
static SDL_GameController *controller;
static int upper_slices, axis_x, axis_y;
static SDL_mutex *lock;
static brk_engine_context_t *engine;
static brk_fx_context_t *fx;
static void *engine_mem, *fx_mem, *fx_pool_mem;
static int16_t *dub_mem;
static brk_fx_t fx_settings;
static brk_fxslot_t fx_ext[2], fx_pads[BRK_PAD_V];
static brk_fxx_t fx_more[BRK_FX_SLOTS];
static brk_mbc_t fx_mbc[BRK_FX_SLOTS];
static unsigned fx_selected;
static int fx_page, seq_page, slice_page, lower_pads;
static unsigned slice_selected=1u;
static unsigned seq_selected;
static uint8_t pad_held[BRK_PAD_V];
static brk_fxslot_t *fx_slot(unsigned slot);
static int16_t *pcm;
#define WAVE_BINS 512u
static uint16_t wave_peak[WAVE_BINS];
static brk_break_t bank;
static sample_file_t files[MAX_FILES];
static unsigned nfiles, selected;
static char loaded_sample[256];
static char sample_dir[PATH_CAP]="samples", data_dir[PATH_CAP]="data", status[160]="Add WAV files to ./samples";
static float bpm=120.0f;
static int running=1, playing;
static int midi_fd=-1;
static uint8_t midi_status,midi_data[2],midi_needed,midi_have;
static uint16_t midi_held;
static uint64_t midi_last_clock,midi_clock_sum,midi_clock_frequency;
static unsigned midi_clock_intervals;
static int16_t record_ring[REC_RING_FRAMES*2u];
static SDL_atomic_t record_read,record_write,record_enabled,record_overflow;
static FILE *record_fp;
static const char *capture_target;
static int capture_error;
static uint32_t record_bytes;
static int record_failed;
static char record_path[PATH_CAP];
#define BOY_STATE_VERSION 2u
typedef struct {
 char magic[8];
 uint32_t version;
 float bpm;
 char sample_name[256];
 uint32_t slice[17];
 brk_step_t steps[BRK_STEPS_PER_BAR];
 brk_fx_t fx;
 brk_fxslot_t ext[2];
 brk_fxx_t more[BRK_FX_SLOTS];
 brk_mbc_t mbc[BRK_FX_SLOTS];
 brk_fxslot_t pads[BRK_PAD_V];
} boy_state_t;

static void message(const char *s){snprintf(status,sizeof status,"%s",s);}
static void *align_pointer(void *memory,size_t alignment){
 uintptr_t address=(uintptr_t)memory;size_t remainder=(size_t)(address%alignment);
 if(remainder)address+=alignment-remainder;
 return (void*)address;
}
static int suffix(const char *s,const char *x){size_t a=strlen(s),b=strlen(x);return a>=b&&!strcasecmp(s+a-b,x);}
static int compare_files(const void *a,const void *b)
{
 const sample_file_t *x=(const sample_file_t*)a,*y=(const sample_file_t*)b;
 return strcasecmp(x->name,y->name);
}
static void scan_directory(const char *directory,const char *prefix,unsigned depth){
 DIR *d=opendir(directory);struct dirent *entry;if(!d)return;
 while((entry=readdir(d))&&nfiles<MAX_FILES){
  if(entry->d_name[0]=='.')continue;
  char full[PATH_CAP],relative[256];
  int pn=snprintf(full,sizeof full,"%s/%s",directory,entry->d_name);
  int rn=prefix[0]?snprintf(relative,sizeof relative,"%s/%s",prefix,entry->d_name):snprintf(relative,sizeof relative,"%s",entry->d_name);
  if(pn<=0||(size_t)pn>=sizeof full||rn<=0||(size_t)rn>=sizeof relative)continue;
  struct stat info;if(lstat(full,&info)<0)continue;
  if(S_ISDIR(info.st_mode)){if(depth<2u)scan_directory(full,relative,depth+1u);continue;}
  if(!S_ISREG(info.st_mode)||!suffix(entry->d_name,".wav"))continue;
  snprintf(files[nfiles].name,sizeof files[nfiles].name,"%s",relative);
  snprintf(files[nfiles].path,sizeof files[nfiles].path,"%s",full);
  nfiles++;
 }
 closedir(d);
}
static void scan(void){
 nfiles=0;scan_directory(sample_dir,"",0u);
 qsort(files,nfiles,sizeof files[0],compare_files);selected=0;
 message(nfiles?"Choose a WAV and press A / Enter":"No WAV files found in ./samples");
}
/* SDL decodes supported WAV encodings; convert once to the engine's mono 44.1 kHz PCM format. */
static int load_wav(const char *path){
 SDL_AudioSpec source, target;Uint8 *source_data=NULL,*converted=NULL;Uint32 source_bytes=0;SDL_AudioCVT cvt;
 if(!SDL_LoadWAV(path,&source,&source_data,&source_bytes)){message(SDL_GetError());return -1;}
 SDL_zero(target);target.freq=44100;target.format=AUDIO_S16SYS;target.channels=1;
 int needed=SDL_BuildAudioCVT(&cvt,source.format,source.channels,source.freq,target.format,target.channels,target.freq);
 if(needed<0){SDL_FreeWAV(source_data);message("Unsupported WAV encoding");return -1;}
 Uint8 *audio_data=source_data;Uint32 audio_bytes=source_bytes;
 if(needed>0){
  if(source_bytes>(Uint32)(INT_MAX/(cvt.len_mult?cvt.len_mult:1))){SDL_FreeWAV(source_data);message("WAV is too large");return -1;}
  cvt.len=(int)source_bytes;cvt.buf=(Uint8*)SDL_malloc((size_t)source_bytes*(size_t)cvt.len_mult);
  if(!cvt.buf){SDL_FreeWAV(source_data);message("WAV conversion allocation failed");return -1;}
  memcpy(cvt.buf,source_data,source_bytes);
  if(SDL_ConvertAudio(&cvt)<0){SDL_free(cvt.buf);SDL_FreeWAV(source_data);message("WAV conversion failed");return -1;}
  converted=cvt.buf;audio_data=converted;audio_bytes=(Uint32)cvt.len_cvt;
 }
 uint32_t frames=audio_bytes/sizeof(int16_t);
 if(frames<16u){if(converted)SDL_free(converted);SDL_FreeWAV(source_data);message("WAV is too short");return -1;}
 int16_t *next=(int16_t*)malloc((size_t)frames*sizeof(int16_t));
 if(!next){if(converted)SDL_free(converted);SDL_FreeWAV(source_data);message("Sample memory allocation failed");return -1;}
 memcpy(next,audio_data,(size_t)frames*sizeof(int16_t));
 if(converted)SDL_free(converted);SDL_FreeWAV(source_data);
 int16_t *old_pcm=pcm;pcm=next;memset(&bank,0,sizeof bank);
 for(uint32_t b=0;b<WAVE_BINS;b++){uint32_t lo=(uint32_t)(((uint64_t)b*frames)/WAVE_BINS),hi=(uint32_t)(((uint64_t)(b+1u)*frames)/WAVE_BINS);uint16_t peak=0;for(uint32_t i=lo;i<hi;i++){int v=pcm[i];if(v<0)v=-v;if(v>peak)peak=(uint16_t)v;}wave_peak[b]=peak;}
 bank.pcm=pcm;bank.len=frames;bank.rate=44100u;bank.bpm_x100=(uint32_t)(bpm*100.0f);
 float bars_f=((float)frames*bpm)/(44100.0f*240.0f);
 uint32_t bars=(uint32_t)(bars_f+0.5f);if(bars<1u)bars=1u;if(bars>4u)bars=4u;bank.bars=bars;
 bank.nslices=16u;for(uint32_t i=0;i<=16u;i++)bank.slice[i]=(uint32_t)(((uint64_t)frames*i)/16u);
 const char*n=strrchr(path,'/');n=n?n+1:path;snprintf(bank.name,sizeof bank.name,"%.12s",n);
 const char *relative=path;size_t root_len=strlen(sample_dir);
 if(strncmp(path,sample_dir,root_len)==0&&path[root_len]=='/')relative=path+root_len+1u;
 while(*relative=='/')relative++;
 snprintf(loaded_sample,sizeof loaded_sample,"%s",relative);
 SDL_LockMutex(lock);brk_set_break_ctx(engine,&bank);brk_tempo_ctx(engine,bpm);SDL_UnlockMutex(lock);
 free(old_pcm);
 snprintf(status,sizeof status,"Loaded %.120s",n);return 0;
}
static void audio_cb(void*u,Uint8*stream,int bytes){
 (void)u;int16_t*out=(int16_t*)stream;unsigned frames=(unsigned)bytes/4,done=0;
 while(done<frames){unsigned n=frames-done;if(n>BLOCK)n=BLOCK;float mono[BLOCK],echo[BLOCK],verb[BLOCK],l[BLOCK],r[BLOCK];brk_status_t state;
  SDL_LockMutex(lock);brk_engine_context_render(engine,mono,n);brk_sends_ctx(engine,echo,verb);brk_status_ctx(engine,&state);brk_fx_process_ctx(fx,mono,NULL,echo,verb,NULL,l,r,n,state.pads);SDL_UnlockMutex(lock);
  for(unsigned i=0;i<n;i++){float a=l[i],b=r[i];if(a>1)a=1;if(a< -1)a=-1;if(b>1)b=1;if(b< -1)b=-1;out[(done+i)*2]=(int16_t)(a*32767);out[(done+i)*2+1]=(int16_t)(b*32767);}
  if(SDL_AtomicGet(&record_enabled)){
   uint32_t w=(uint32_t)SDL_AtomicGet(&record_write),ridx=(uint32_t)SDL_AtomicGet(&record_read);
   for(unsigned i=0;i<n;i++){
    uint32_t next=(w+1u)&REC_RING_MASK;
    if(next==ridx){SDL_AtomicSet(&record_overflow,1);SDL_AtomicSet(&record_enabled,0);break;}
    record_ring[w*2u]=out[(done+i)*2u];record_ring[w*2u+1u]=out[(done+i)*2u+1u];w=next;
   }
   SDL_AtomicSet(&record_write,(int)w);
  }
  done+=n;
 }
}
/* Compact built-in 3x5 font keeps the handheld UI independent of optional SDL_ttf packages. */
static const uint8_t font3x5[36][5]={
 {7,5,5,5,7},{2,6,2,2,7},{6,1,7,4,7},{6,1,3,1,6},{5,5,7,1,1},
 {7,4,6,1,6},{3,4,7,5,7},{7,1,2,2,2},{7,5,7,5,7},{7,5,7,1,6},
 {2,5,7,5,5},{6,5,6,5,6},{3,4,4,4,3},{6,5,5,5,6},{7,4,6,4,7},
 {7,4,6,4,4},{3,4,5,5,3},{5,5,7,5,5},{7,2,2,2,7},{1,1,1,5,2},
 {5,5,6,5,5},{4,4,4,4,7},{5,7,7,5,5},{5,7,7,7,5},{2,5,5,5,2},
 {6,5,6,4,4},{2,5,5,3,1},{6,5,6,5,5},{3,4,2,1,6},{7,2,2,2,2},
 {5,5,5,5,7},{5,5,5,5,2},{5,5,7,7,5},{5,5,2,5,5},{5,5,2,2,2},{7,1,2,4,7}
};
static void draw_text(int x,int y,const char *text,int scale,Uint8 r,Uint8 g,Uint8 b){
 SDL_SetRenderDrawColor(ren,r,g,b,255);
 for(const unsigned char*p=(const unsigned char*)text;*p;p++){
  unsigned char ch=(unsigned char)toupper(*p);int index=-1;uint8_t special[5]={0,0,0,0,0};const uint8_t*rows=special;
  if(ch>='0'&&ch<='9')index=ch-'0';else if(ch>='A'&&ch<='Z')index=10+ch-'A';
  if(index>=0)rows=font3x5[index];
  else if(ch=='.'){special[4]=2;}else if(ch=='-'){special[2]=7;}else if(ch==':'){special[1]=2;special[3]=2;}
  else if(ch=='/'){special[0]=1;special[1]=1;special[2]=2;special[3]=4;special[4]=4;}
  else if(ch=='_'){special[4]=7;}else if(ch=='+'){special[1]=2;special[2]=7;special[3]=2;}
  if(ch!=' ')for(int row=0;row<5;row++)for(int col=0;col<3;col++)if(rows[row]&(1u<<(2-col))){SDL_Rect q={x+col*scale,y+row*scale,scale,scale};SDL_RenderFillRect(ren,&q);}
  x+=4*scale;
 }
}
static void fill_rect(int x,int y,int w,int h,Uint8 r,Uint8 g,Uint8 b){
 SDL_SetRenderDrawColor(ren,r,g,b,255);SDL_Rect q={x,y,w,h};SDL_RenderFillRect(ren,&q);
}
static void present_frame(void){
 if(capture_target){
  int w=0,h=0;SDL_GetRendererOutputSize(ren,&w,&h);
  SDL_Surface *surface=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_ARGB8888);
  if(!surface)capture_error=1;
  else{
   if(SDL_RenderReadPixels(ren,NULL,surface->format->format,surface->pixels,surface->pitch)<0||SDL_SaveBMP(surface,capture_target)<0)capture_error=1;
   SDL_FreeSurface(surface);
  }
  capture_target=NULL;
 }
 SDL_RenderPresent(ren);
}
static void draw_record_badge(int w,int scale){
 if(!record_fp)return;
 fill_rect(w-66*scale,14*scale,52*scale,28*scale,126,42,30);
 draw_text(w-60*scale,21*scale,"REC",2*scale,255,220,190);
}
static void draw_slice_editor(int w,int h,int scale){
 char line[96];fill_rect(0,0,w,76*scale,42,34,30);fill_rect(20*scale,18*scale,9*scale,30*scale,230,164,70);
 draw_text(40*scale,18*scale,"SLICE EDITOR",3*scale,244,222,190);draw_record_badge(w,scale);
 snprintf(line,sizeof line,"SLICE %02u",slice_selected);draw_text(w-120*scale,20*scale,line,2*scale,230,164,70);
 draw_text(24*scale,96*scale,"WAVEFORM / 16 CUTS",2*scale,191,151,108);
 int x0=24*scale,x1=w-24*scale,y0=132*scale,y1=h-112*scale;
 fill_rect(x0,y0,x1-x0,y1-y0,32,28,26);
 if(bank.pcm&&bank.len){
  int mid=(y0+y1)/2,half=(y1-y0)/2-8*scale;SDL_SetRenderDrawColor(ren,120,105,90,255);
  for(int x=x0+1;x<x1-1;x++){
   uint32_t begin=(uint32_t)(((uint64_t)(x-x0)*WAVE_BINS)/(uint32_t)(x1-x0));
   uint32_t end=(uint32_t)(((uint64_t)(x-x0+1)*WAVE_BINS)/(uint32_t)(x1-x0));
   if(end<=begin)end=begin+1u;if(end>WAVE_BINS)end=WAVE_BINS;
   uint16_t peak=0;for(uint32_t i=begin;i<end;i++)if(wave_peak[i]>peak)peak=wave_peak[i];
   int amp=(int)((int64_t)peak*half/32768);SDL_RenderDrawLine(ren,x,mid-amp,x,mid+amp);
  }
  for(unsigned i=0;i<=16;i++){
   int x=x0+(int)(((uint64_t)bank.slice[i]*(uint32_t)(x1-x0))/bank.len);
   SDL_SetRenderDrawColor(ren,i==slice_selected?230:82,i==slice_selected?164:70,i==slice_selected?70:58,255);
   SDL_RenderDrawLine(ren,x,y0,x,y1);
  }
  int sx=x0+(int)(((uint64_t)bank.slice[slice_selected]*(uint32_t)(x1-x0))/bank.len);
  fill_rect(sx-2*scale,y0,4*scale,y1-y0,230,164,70);
  snprintf(line,sizeof line,"START %u / %u",bank.slice[slice_selected],bank.len);
  draw_text(24*scale,h-96*scale,line,2*scale,236,207,164);
 }else draw_text(24*scale,y0+20*scale,"LOAD A WAV FIRST",2*scale,230,164,70);
 fill_rect(0,h-48*scale,w,48*scale,42,34,30);
 draw_text(20*scale,h-34*scale,"C PAGE  LEFT RIGHT CUT  UP DOWN MOVE  PGUP PGDN FINE  F5 SAVE",scale,236,207,164);
 present_frame();
}
static void slice_boundary_select(int direction){if(direction>0){if(slice_selected<15u)slice_selected++;}else if(slice_selected>1u)slice_selected--;}
static void slice_boundary_move(int direction,int fine){
 if(!bank.pcm||!bank.len||slice_selected<1u||slice_selected>15u)return;
 uint32_t min_gap=bank.len/64u;if(!min_gap)min_gap=1u;uint32_t step=fine?1u:(bank.len/256u);if(step<min_gap)step=min_gap;
 uint32_t lo=bank.slice[slice_selected-1]+min_gap,hi=bank.slice[slice_selected+1]-min_gap;
 uint32_t pos=bank.slice[slice_selected];
 if(direction>0){if(pos<hi)pos=pos+step>hi?hi:pos+step;}
 else if(pos>lo)pos=pos<lo+step?lo:pos-step;
 bank.slice[slice_selected]=pos;
 SDL_LockMutex(lock);brk_set_break_ctx(engine,&bank);SDL_UnlockMutex(lock);
 snprintf(status,sizeof status,"Slice %u boundary %u",slice_selected,pos);
}
static void draw(void){
 int w,h;char title[320],line[64];brk_status_t state;brk_fx_meter_t meter;
 SDL_LockMutex(lock);brk_status_ctx(engine,&state);brk_fx_meter_ctx(fx,fx_selected,&meter);SDL_UnlockMutex(lock);
 if(nfiles)snprintf(title,sizeof title,"CHOPPAH BOY | %s | %.1f BPM | %s",files[selected].name,bpm,status);
 else snprintf(title,sizeof title,"CHOPPAH BOY | %.1f BPM | %s",bpm,status);
 SDL_SetWindowTitle(win,title);
 SDL_GetRendererOutputSize(ren,&w,&h);int scale=w/360;if(scale<1)scale=1;if(scale>3)scale=3;
 SDL_SetRenderDrawColor(ren,22,19,18,255);SDL_RenderClear(ren);
 if(slice_page){draw_slice_editor(w,h,scale);return;}
 if(fx_page){
  fill_rect(0,0,w,76*scale,42,34,30);fill_rect(20*scale,18*scale,9*scale,30*scale,230,164,70);
  draw_text(40*scale,18*scale,"FX CHAIN",3*scale,244,222,190);
  snprintf(line,sizeof line,"WET %d",(int)(fx_settings.wet*100.0f));draw_text(w-100*scale,20*scale,line,2*scale,230,164,70);draw_record_badge(w,scale);
  int gx=24*scale,gy=110*scale,gap=12*scale,cw=(w-2*gx-2*gap)/3,ch=(h-190*scale-gap)/2;
  for(unsigned i=0;i<BRK_FX_SLOTS;i++){
   brk_fxslot_t *slot=fx_slot(i);int x=gx+(int)(i%3)*(cw+gap),y=gy+(int)(i/3)*(ch+gap);
   fill_rect(x,y,cw,ch,i==fx_selected?91:42,i==fx_selected?55:36,i==fx_selected?38:32);
   snprintf(line,sizeof line,"SLOT %u",i+1);draw_text(x+10*scale,y+10*scale,line,2*scale,191,151,108);
   draw_text(x+10*scale,y+40*scale,BRK_FXT_NAME[slot->type],2*scale,244,222,190);
   draw_text(x+10*scale,y+68*scale,slot->on?"ON":"BYPASS",2*scale,slot->on?230:150,slot->on?164:145,slot->on?70:135);
   snprintf(line,sizeof line,"MIX %u",(unsigned)(slot->mix*100.0f));draw_text(x+10*scale,y+96*scale,line,2*scale,185,170,145);
   if(i==fx_selected){fill_rect(x+10*scale,y+ch-16*scale,cw-20*scale,5*scale,60,50,44);float level=meter.out;if(level<0)level=0;if(level>1)level=1;fill_rect(x+10*scale,y+ch-16*scale,(int)((cw-20*scale)*level),5*scale,230,164,70);}
  }
  fill_rect(0,h-48*scale,w,48*scale,42,34,30);
  draw_text(20*scale,h-34*scale,"LEFT RIGHT SLOT  E TYPE  T BYPASS  COMMA PERIOD MIX  W V WET  A BYPASS B TYPE",scale,236,207,164);
  present_frame();return;
 }
 if(seq_page){
  fill_rect(0,0,w,76*scale,42,34,30);fill_rect(20*scale,18*scale,9*scale,30*scale,230,164,70);
  draw_text(40*scale,18*scale,"STEP SEQUENCER",3*scale,244,222,190);
  snprintf(line,sizeof line,"BPM %.1f",bpm);draw_text(w-120*scale,20*scale,line,2*scale,230,164,70);draw_record_badge(w,scale);draw_record_badge(w,scale);
  draw_text(24*scale,100*scale,"ONE LANE  16 STEPS",2*scale,191,151,108);
  brk_step_t steps[BRK_STEPS_PER_BAR];SDL_LockMutex(lock);for(unsigned i=0;i<BRK_STEPS_PER_BAR;i++)brk_step_get_ctx(engine,i,&steps[i]);SDL_UnlockMutex(lock);
  int left=20*scale,gap=2*scale,cw=(w-40*scale-15*gap)/16,top=150*scale,ch=110*scale;
  for(unsigned i=0;i<BRK_STEPS_PER_BAR;i++){
   int x=left+(int)i*(cw+gap),active=(int)i==state.bar16;brk_step_t *st=&steps[i];
   fill_rect(x,top,cw,ch,active?190:(st->on?75:38),active?112:(st->on?70:35),active?54:(st->on?60:34));
   snprintf(line,sizeof line,"%02u",i+1);draw_text(x+3*scale,top+7*scale,line,scale,active?255:190,active?225:180,active?170:150);
   if(st->slice<0)snprintf(line,sizeof line,"LOOP");else snprintf(line,sizeof line,"S%02d",(unsigned)st->slice+1u);
   draw_text(x+3*scale,top+30*scale,line,scale,st->on?245:125,st->on?215:125,st->on?170:125);
   snprintf(line,sizeof line,"R%u",st->ratchet);draw_text(x+3*scale,top+53*scale,line,scale,st->on?210:115,st->on?180:115,st->on?145:115);
   snprintf(line,sizeof line,"P%u",st->prob);draw_text(x+3*scale,top+76*scale,line,scale,st->on?210:115,st->on?180:115,st->on?145:115);
   if(i==seq_selected)fill_rect(x,top+ch-5*scale,cw,5*scale,230,164,70);
  }
  fill_rect(0,h-48*scale,w,48*scale,42,34,30);
  draw_text(20*scale,h-36*scale,"S / R3 PAGE  ARROWS STEP  UP DOWN SLICE  ENTER ON  R RATC  P PROB  Z X PITCH",scale,236,207,164);
  present_frame();return;
 }
 fill_rect(0,0,w,76*scale,42,34,30);
 fill_rect(20*scale,18*scale,9*scale,30*scale,230,164,70);
 draw_text(40*scale,18*scale,"CHOPPAH BOY",3*scale,244,222,190);
 snprintf(line,sizeof line,"BPM %.1f",bpm);draw_text(w-120*scale,20*scale,line,2*scale,230,164,70);
 draw_text(24*scale,88*scale,"SAMPLES",2*scale,191,151,108);
 int list_x=20*scale,list_y=110*scale,list_w=w*35/100,list_h=h-164*scale;
 fill_rect(list_x,list_y,list_w,list_h,32,28,26);
 int row_h=22*scale,visible=(list_h-12*scale)/row_h;if(visible<1)visible=1;
 unsigned first=selected>= (unsigned)visible?selected-(unsigned)visible+1u:0u;
 for(int row=0;row<visible&&first+(unsigned)row<nfiles;row++){
  unsigned ix=first+(unsigned)row;int y=list_y+6*scale+row*row_h;
  if(ix==selected)fill_rect(list_x+4*scale,y-2*scale,list_w-8*scale,row_h,88,54,39);
  char name[48];snprintf(name,sizeof name,"%.30s",files[ix].name);
  draw_text(list_x+10*scale,y,name,scale,ix==selected?255:180,ix==selected?210:178,ix==selected?142:166);
 }
 int grid_x=list_x+list_w+20*scale,grid_y=110*scale,gap=8*scale;
 int grid_w=w-grid_x-20*scale,grid_h=h-190*scale;
 int cw=(grid_w-3*gap)/4,ch=(grid_h-3*gap)/4;
 draw_text(grid_x,88*scale,"BREAK SLICES",2*scale,191,151,108);
 for(int i=0;i<16;i++){
  int x=grid_x+(i%4)*(cw+gap),y=grid_y+(i/4)*(ch+gap);
  int active=state.slice==i;
  fill_rect(x,y,cw,ch,active?190:67,active?112:73,active?54:68);
  snprintf(line,sizeof line,"%02d",i+1);draw_text(x+10*scale,y+10*scale,line,3*scale,active?255:210,active?226:194,active?170:154);
 }
 if(bank.pcm&&bank.len){
  float p=state.pos/(float)bank.len;if(p<0)p=0;if(p>1)p=1;
  fill_rect(grid_x,grid_y+grid_h+8*scale,grid_w,4*scale,62,52,46);
  fill_rect(grid_x,grid_y+grid_h+8*scale,(int)(grid_w*p),4*scale,230,164,70);
 }
 fill_rect(0,h-48*scale,w,48*scale,42,34,30);
 draw_text(20*scale,h-38*scale,status,scale,236,207,164);
 draw_text(20*scale,h-18*scale,"L1 PADS  R1 UPPER BANK  START PLAY  BACK LOAD  GUIDE QUIT",scale,165,148,125);
 present_frame();
}
typedef enum { BOY_SCREEN_PERFORMANCE=0, BOY_SCREEN_FX_CHAIN, BOY_SCREEN_SEQUENCER, BOY_SCREEN_SLICE_EDITOR } boy_screen_id_t;
typedef struct { boy_screen_id_t id; const char *slug; const char *title; } boy_screen_t;
/* One registry drives screen identity, capture order, and generated documentation. */
static const boy_screen_t boy_screens[]={
 {BOY_SCREEN_PERFORMANCE,"01-performance","Performance"},
 {BOY_SCREEN_FX_CHAIN,"02-fx-chain","FX chain"},
 {BOY_SCREEN_SEQUENCER,"03-sequencer","Step sequencer"},
 {BOY_SCREEN_SLICE_EDITOR,"04-slice-editor","Slice editor"}
};
#define BOY_SCREEN_COUNT (sizeof boy_screens/sizeof boy_screens[0])
static boy_screen_id_t active_screen=BOY_SCREEN_PERFORMANCE;
static void show_screen(boy_screen_id_t id){
 active_screen=id;fx_page=id==BOY_SCREEN_FX_CHAIN;seq_page=id==BOY_SCREEN_SEQUENCER;slice_page=id==BOY_SCREEN_SLICE_EDITOR;
 message(boy_screens[(unsigned)id].title);
}
static int capture_screen(const char *directory,const char *name){
 char path[PATH_CAP];int n=snprintf(path,sizeof path,"%s/%s.bmp",directory,name);
 if(n<=0||(size_t)n>=sizeof path)return -1;
 capture_target=path;capture_error=0;draw();return capture_error?-1:0;
}
static brk_fxslot_t *fx_slot(unsigned slot){return slot<BRK_FX_SAVED?&fx_settings.slot[slot]:&fx_ext[slot-BRK_FX_SAVED];}
static void fx_commit(void){
 SDL_LockMutex(lock);
 brk_fx_set_ctx(fx,&fx_settings);
 for(unsigned i=BRK_FX_SAVED;i<BRK_FX_SLOTS;i++)brk_fx_set_ext_ctx(fx,i,&fx_ext[i-BRK_FX_SAVED]);
 for(unsigned i=0;i<BRK_FX_SLOTS;i++){
  fx_more[i].type=fx_slot(i)->type;brk_fx_set_fxx_ctx(fx,i,&fx_more[i]);
  if(fx_slot(i)->type==FXT_MBCOMP)brk_fx_set_mbc_ctx(fx,i,&fx_mbc[i]);
 }
 brk_fx_watch_ctx(fx,fx_selected);
 SDL_UnlockMutex(lock);
}
static void fx_init(void){
 brk_fx_defaults(&fx_settings);
 brk_fx_slot_defaults(&fx_settings.slot[0],FXT_FILTER);fx_settings.slot[0].on=1u;
 brk_fx_slot_defaults(&fx_settings.slot[1],FXT_DRIVE);fx_settings.slot[1].on=1u;
 brk_fx_slot_defaults(&fx_settings.slot[2],FXT_REVERB);fx_settings.slot[2].on=1u;fx_settings.slot[2].mix=0.22f;
 brk_fx_slot_defaults(&fx_settings.slot[3],FXT_EMPTY);
 for(unsigned i=0;i<2;i++)brk_fx_slot_defaults(&fx_ext[i],FXT_EMPTY);
 for(unsigned i=0;i<BRK_FX_SLOTS;i++){brk_fxx_defaults(&fx_more[i],fx_slot(i)->type);brk_mbc_defaults(&fx_mbc[i]);}
 static const uint8_t pad_types[BRK_PAD_V]={FXT_FILTER,FXT_CRUNCH,FXT_REVERB,FXT_DELAY};
 for(unsigned i=0;i<BRK_PAD_V;i++){brk_fx_slot_defaults(&fx_pads[i],pad_types[i]);fx_pads[i].on=1u;}
 brk_dub_params_t dub;brk_fx_dub_preset(0u,&dub);
 SDL_LockMutex(lock);
 brk_fx_pad_buffer_ctx(fx,fx_pool_mem);
 brk_fx_delay_buffer_ctx(fx,dub_mem,65536u);
 brk_fx_set_dub_ctx(fx,BRK_DUB_CHAIN,&dub);brk_fx_set_dub_ctx(fx,BRK_DUB_PAD,&dub);
 brk_fx_set_ctx(fx,&fx_settings);
 for(unsigned i=BRK_FX_SAVED;i<BRK_FX_SLOTS;i++)brk_fx_set_ext_ctx(fx,i,&fx_ext[i-BRK_FX_SAVED]);
 for(unsigned i=0;i<BRK_FX_SLOTS;i++)brk_fx_set_fxx_ctx(fx,i,&fx_more[i]);
 for(unsigned i=0;i<BRK_PAD_V;i++)brk_fx_set_pad_ctx(fx,i,&fx_pads[i],0u);
 brk_fx_tempo_ctx(fx,bpm);brk_fx_watch_ctx(fx,fx_selected);
 SDL_UnlockMutex(lock);
}
static int state_file_path(char *path,size_t cap){
 if(mkdir(data_dir,0755)<0&&errno!=EEXIST)return -1;
 int n=snprintf(path,cap,"%s/state.bin",data_dir);return n>0&&(size_t)n<cap?0:-1;
}
static void put_u16le(uint8_t *p,uint16_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}
static void put_u32le(uint8_t *p,uint32_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);p[2]=(uint8_t)(v>>16);p[3]=(uint8_t)(v>>24);}
static int record_header(FILE *fp,uint32_t bytes){
 uint8_t h[44]={0};memcpy(h,"RIFF",4);put_u32le(h+4,36u+bytes);memcpy(h+8,"WAVEfmt ",8);
 put_u32le(h+16,16u);put_u16le(h+20,1u);put_u16le(h+22,2u);put_u32le(h+24,44100u);
 put_u32le(h+28,176400u);put_u16le(h+32,4u);put_u16le(h+34,16u);memcpy(h+36,"data",4);put_u32le(h+40,bytes);
 return fseek(fp,0,SEEK_SET)==0&&fwrite(h,1,sizeof h,fp)==sizeof h?0:-1;
}
static void record_finish(void){
 if(!record_fp)return;
 FILE *fp=record_fp;record_fp=NULL;
 int header_ok=record_header(fp,record_bytes)==0&&fflush(fp)==0;
 int close_ok=fclose(fp)==0;
 if(header_ok&&close_ok&&!record_failed&&!SDL_AtomicGet(&record_overflow))snprintf(status,sizeof status,"Saved %.110s",record_path);
 else snprintf(status,sizeof status,"Partial recording: %.100s",record_path);
}
static void record_drain(void){
 if(!record_fp)return;
 uint32_t r=(uint32_t)SDL_AtomicGet(&record_read);
 for(;;){
  uint32_t w=(uint32_t)SDL_AtomicGet(&record_write);if(r==w)break;
  uint32_t count=w>r?w-r:REC_RING_FRAMES-r;
  uint32_t max_frames=(UINT32_MAX-36u-record_bytes)/4u;
  if(!max_frames){record_failed=1;SDL_AtomicSet(&record_enabled,0);break;}
  if(count>max_frames){count=max_frames;record_failed=1;SDL_AtomicSet(&record_enabled,0);}
  size_t wrote=fwrite(&record_ring[r*2u],4u,count,record_fp);
  record_bytes+=(uint32_t)wrote*4u;r=(r+(uint32_t)wrote)&REC_RING_MASK;SDL_AtomicSet(&record_read,(int)r);
  if(wrote!=count){record_failed=1;SDL_AtomicSet(&record_enabled,0);break;}
 }
 if(!SDL_AtomicGet(&record_enabled))record_finish();
}
static void record_start(void){
 char state_path[PATH_CAP],stamp[32];time_t now=time(NULL);struct tm local;
 if(state_file_path(state_path,sizeof state_path)<0||!localtime_r(&now,&local)||!strftime(stamp,sizeof stamp,"%Y%m%d-%H%M%S",&local)){message("Cannot create recording path");return;}
 int fd=-1;
 for(unsigned i=0;i<1000u;i++){
  int n=snprintf(record_path,sizeof record_path,"%s/recording-%s-%03u.wav",data_dir,stamp,i);
  if(n<=0||(size_t)n>=sizeof record_path)break;
  fd=open(record_path,O_CREAT|O_EXCL|O_WRONLY,0644);
  if(fd>=0)break;
  if(errno!=EEXIST)break;
 }
 if(fd<0){message("Cannot create recording file");return;}
 record_fp=fdopen(fd,"wb");
 if(!record_fp){close(fd);unlink(record_path);message("Cannot open recording stream");return;}
 record_bytes=0;record_failed=0;
 SDL_AtomicSet(&record_overflow,0);
 if(record_header(record_fp,0u)<0||fflush(record_fp)!=0){fclose(record_fp);record_fp=NULL;unlink(record_path);message("Cannot initialize WAV recording");return;}
 SDL_LockAudioDevice(audio);
 SDL_AtomicSet(&record_read,0);SDL_AtomicSet(&record_write,0);SDL_AtomicSet(&record_enabled,1);
 SDL_UnlockAudioDevice(audio);
 snprintf(status,sizeof status,"Recording %.110s",record_path);
}
static void record_stop(void){
 if(!record_fp)return;
 SDL_LockAudioDevice(audio);SDL_AtomicSet(&record_enabled,0);SDL_UnlockAudioDevice(audio);
 record_drain();
}
static void record_toggle(void){if(record_fp)record_stop();else record_start();}
static uint32_t read_u32le(const uint8_t *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static int record_self_test(void){
 record_start();if(!record_fp)return 0;
 SDL_PauseAudioDevice(audio,0);SDL_Delay(120);record_stop();SDL_PauseAudioDevice(audio,1);
 FILE *fp=fopen(record_path,"rb");if(!fp)return 0;
 uint8_t h[44];int ok=fread(h,1,sizeof h,fp)==sizeof h;
 if(ok)ok=memcmp(h,"RIFF",4)==0&&memcmp(h+8,"WAVEfmt ",8)==0&&memcmp(h+36,"data",4)==0&&record_bytes>0u&&!record_failed&&!SDL_AtomicGet(&record_overflow);
 if(ok){if(fseek(fp,0,SEEK_END)!=0)ok=0;else{long size=ftell(fp);ok=read_u32le(h+4)==36u+record_bytes&&read_u32le(h+40)==record_bytes&&size==(long)(44u+record_bytes);}}
 fclose(fp);remove(record_path);return ok;
}

static float unit_value(float v){if(v!=v)return 0.0f;if(v<0.0f)return 0.0f;if(v>1.0f)return 1.0f;return v;}
static float signed_unit(float v){if(v!=v)return 0.0f;if(v< -1.0f)return -1.0f;if(v>1.0f)return 1.0f;return v;}
static void save_state(void){
 boy_state_t st;char path[PATH_CAP];memset(&st,0,sizeof st);memcpy(st.magic,"CHOPPAH",7);st.version=BOY_STATE_VERSION;st.bpm=bpm;
 snprintf(st.sample_name,sizeof st.sample_name,"%s",loaded_sample);
 SDL_LockMutex(lock);
 for(unsigned i=0;i<BRK_STEPS_PER_BAR;i++)brk_step_get_ctx(engine,i,&st.steps[i]);
 if(bank.pcm)memcpy(st.slice,bank.slice,sizeof st.slice);
 st.fx=fx_settings;memcpy(st.ext,fx_ext,sizeof fx_ext);memcpy(st.more,fx_more,sizeof fx_more);memcpy(st.mbc,fx_mbc,sizeof fx_mbc);memcpy(st.pads,fx_pads,sizeof fx_pads);
 SDL_UnlockMutex(lock);
 if(state_file_path(path,sizeof path)<0){message("Cannot create data directory");return;}
 char tmp[PATH_CAP];int n=snprintf(tmp,sizeof tmp,"%s.tmp",path);
 if(n<=0||(size_t)n>=sizeof tmp){message("Session path too long");return;}
 FILE *fp=fopen(tmp,"wb");if(!fp){message("Cannot save session");return;}
 size_t wrote=fwrite(&st,1,sizeof st,fp);
 int flushed=fflush(fp)==0;
 int synced=flushed&&fsync(fileno(fp))==0;
 int closed=fclose(fp)==0;
 if(wrote!=sizeof st||!synced||!closed||rename(tmp,path)<0){
  remove(tmp);message("Session save failed");return;
 }
 message("Session saved");
}
static void load_state(void){
 boy_state_t st;char path[PATH_CAP];if(state_file_path(path,sizeof path)<0)return;
 FILE *fp=fopen(path,"rb");if(!fp){message("New session");return;}
 size_t got=fread(&st,1,sizeof st,fp);int extra=fgetc(fp);int read_error=ferror(fp);fclose(fp);
 if(got!=sizeof st||extra!=EOF||read_error||memcmp(st.magic,"CHOPPAH",7)!=0||st.version!=BOY_STATE_VERSION){message("Session file is incompatible");return;}
 if(st.bpm>=60.0f&&st.bpm<=200.0f&&st.bpm==st.bpm)bpm=st.bpm;
 fx_settings=st.fx;memcpy(fx_ext,st.ext,sizeof fx_ext);memcpy(fx_more,st.more,sizeof fx_more);memcpy(fx_mbc,st.mbc,sizeof fx_mbc);memcpy(fx_pads,st.pads,sizeof fx_pads);
 fx_settings.wet=unit_value(fx_settings.wet);fx_settings.dj=signed_unit(fx_settings.dj);
 fx_settings.flt_target=signed_unit(fx_settings.flt_target);fx_settings.flt_res=unit_value(fx_settings.flt_res);fx_settings.flt_speed=unit_value(fx_settings.flt_speed);
 fx_settings.dub_fb=unit_value(fx_settings.dub_fb);if(fx_settings.dub_fb>0.95f)fx_settings.dub_fb=0.95f;
 fx_settings.dub_tone=unit_value(fx_settings.dub_tone);fx_settings.dub_mix=unit_value(fx_settings.dub_mix);
 if(fx_settings.dub_div>=BRK_DUB_DIVS)fx_settings.dub_div=0u;
 for(unsigned i=0;i<BRK_FX_SAVED;i++){
  brk_fxslot_t *slot=&fx_settings.slot[i];if(slot->type>=BRK_NFXT||slot->type==FXT_TAPE)brk_fx_slot_defaults(slot,FXT_EMPTY);
  slot->on=slot->on?1u:0u;slot->mix=unit_value(slot->mix);for(unsigned p=0;p<3;p++)slot->p[p]=unit_value(slot->p[p]);
 }
 for(unsigned i=0;i<2;i++){
  brk_fxslot_t *slot=&fx_ext[i];if(slot->type>=BRK_NFXT||slot->type==FXT_TAPE)brk_fx_slot_defaults(slot,FXT_EMPTY);
  slot->on=slot->on?1u:0u;slot->mix=unit_value(slot->mix);for(unsigned p=0;p<3;p++)slot->p[p]=unit_value(slot->p[p]);
 }
 for(unsigned i=0;i<BRK_FX_SLOTS;i++){
  fx_more[i].type=fx_slot(i)->type;for(unsigned p=0;p<BRK_FXX;p++)fx_more[i].x[p]=unit_value(fx_more[i].x[p]);
  for(unsigned b=0;b<MB_BANDS;b++){
   fx_mbc[i].thr[b]=unit_value(fx_mbc[i].thr[b]);fx_mbc[i].ratio[b]=unit_value(fx_mbc[i].ratio[b]);
   fx_mbc[i].att[b]=unit_value(fx_mbc[i].att[b]);fx_mbc[i].rel[b]=unit_value(fx_mbc[i].rel[b]);fx_mbc[i].gain[b]=unit_value(fx_mbc[i].gain[b]);
  }
  fx_mbc[i].xlo=unit_value(fx_mbc[i].xlo);fx_mbc[i].xhi=unit_value(fx_mbc[i].xhi);
  fx_mbc[i].knee=unit_value(fx_mbc[i].knee);fx_mbc[i].out=unit_value(fx_mbc[i].out);
  if(fx_mbc[i].solo>MB_BANDS)fx_mbc[i].solo=0u;
 }
 for(unsigned i=0;i<BRK_PAD_V;i++){
  if(fx_pads[i].type>=BRK_NFXT||fx_pads[i].type==FXT_TAPE)brk_fx_slot_defaults(&fx_pads[i],FXT_FILTER);
  fx_pads[i].mix=unit_value(fx_pads[i].mix);for(unsigned p=0;p<3;p++)fx_pads[i].p[p]=unit_value(fx_pads[i].p[p]);pad_held[i]=0;
 }
 SDL_LockMutex(lock);
 for(unsigned i=0;i<BRK_STEPS_PER_BAR;i++){
  brk_step_t *step=&st.steps[i];if(step->slice<BRK_NO_SLICE||step->slice>=16)step->slice=BRK_NO_SLICE;
  step->on=step->on?1u:0u;if(step->ratchet<1u||step->ratchet>4u)step->ratchet=1u;
  if(step->prob>100u)step->prob=100u;if(step->pitch< -12)step->pitch=-12;if(step->pitch>12)step->pitch=12;
  brk_step_set_ctx(engine,i,step);
 }
 brk_tempo_ctx(engine,bpm);brk_fx_tempo_ctx(fx,bpm);
 for(unsigned i=0;i<BRK_PAD_V;i++)brk_fx_set_pad_ctx(fx,i,&fx_pads[i],0u);
 SDL_UnlockMutex(lock);
 fx_commit();
 st.sample_name[sizeof st.sample_name-1]=0;
 for(unsigned i=0;i<nfiles;i++)if(st.sample_name[0]&&strcmp(files[i].name,st.sample_name)==0){selected=i;load_wav(files[i].path);break;}
 if(bank.pcm&&st.slice[0]==0u&&st.slice[16]==bank.len){int valid=1;for(unsigned i=1;i<=16;i++)if(st.slice[i]<=st.slice[i-1]||st.slice[i]>bank.len)valid=0;if(valid){memcpy(bank.slice,st.slice,sizeof bank.slice);SDL_LockMutex(lock);brk_set_break_ctx(engine,&bank);SDL_UnlockMutex(lock);}}
 message("Session restored");
}
static void fx_select(int direction){fx_selected=(fx_selected+BRK_FX_SLOTS+(direction>0?1:BRK_FX_SLOTS-1))%BRK_FX_SLOTS;fx_commit();}
static void fx_cycle_type(void){
 brk_fxslot_t *slot=fx_slot(fx_selected);unsigned type=slot->type;
 do{type++;if(type>=BRK_NFXT)type=FXT_EMPTY;}while(type==FXT_TAPE);
 brk_fx_slot_defaults(slot,(int)type);slot->on=type!=FXT_EMPTY;
 brk_fxx_defaults(&fx_more[fx_selected],(int)type);brk_mbc_defaults(&fx_mbc[fx_selected]);fx_commit();
}
static void fx_toggle(void){
 brk_fxslot_t *slot=fx_slot(fx_selected);
 if(slot->type==FXT_EMPTY){brk_fx_slot_defaults(slot,FXT_FILTER);slot->on=1u;brk_fxx_defaults(&fx_more[fx_selected],FXT_FILTER);}
 else slot->on=(uint8_t)!slot->on;
 fx_commit();
}
static void fx_mix(float delta){brk_fxslot_t *slot=fx_slot(fx_selected);slot->mix+=delta;if(slot->mix<0)slot->mix=0;if(slot->mix>1)slot->mix=1;fx_commit();}
static void fx_wet(float delta){fx_settings.wet+=delta;if(fx_settings.wet<0)fx_settings.wet=0;if(fx_settings.wet>1)fx_settings.wet=1;fx_commit();}
static void fx_pad_action(unsigned pad,int down){if(pad>=BRK_PAD_V)return;pad_held[pad]=(uint8_t)down;SDL_LockMutex(lock);brk_fx_set_pad_ctx(fx,pad,&fx_pads[pad],(uint32_t)down);SDL_UnlockMutex(lock);}
static void slice_action(int slice,int down){SDL_LockMutex(lock);brk_key_ctx(engine,slice,down);SDL_UnlockMutex(lock);}
static void midi_release_notes(void){
 for(unsigned i=0;i<16u;i++)if(midi_held&(1u<<i))slice_action((int)i,0);
 midi_held=0;
}
static void midi_clock_reset(void){midi_last_clock=0;midi_clock_sum=0;midi_clock_intervals=0;}
static void midi_set_tempo(float value){
 if(value<60.0f)value=60.0f;
 if(value>200.0f)value=200.0f;
 bpm=value;
 SDL_LockMutex(lock);
 brk_tempo_ctx(engine,bpm);
 brk_fx_tempo_ctx(fx,bpm);
 SDL_UnlockMutex(lock);
}
static void midi_realtime(uint8_t byte){
 if(byte==0xF8u){
  if(!midi_clock_frequency)return;
  uint64_t now=SDL_GetPerformanceCounter();
  if(midi_last_clock){
   midi_clock_sum+=now-midi_last_clock;
   midi_clock_intervals++;
   if(midi_clock_intervals>=24u&&midi_clock_sum){
    float next=(float)((60.0*(double)midi_clock_frequency*24.0)/(double)midi_clock_sum);
    midi_set_tempo(next);
    midi_clock_sum=0;
    midi_clock_intervals=0;
   }
  }
  midi_last_clock=now;
 }else if(byte==0xFAu){
  midi_clock_reset();playing=1;
  SDL_LockMutex(lock);brk_play_ctx(engine,1);SDL_UnlockMutex(lock);
  message("MIDI START");
 }else if(byte==0xFBu){
  playing=1;SDL_LockMutex(lock);brk_play_ctx(engine,1);SDL_UnlockMutex(lock);
  message("MIDI CONTINUE");
 }else if(byte==0xFCu){
  playing=0;midi_release_notes();
  SDL_LockMutex(lock);brk_play_ctx(engine,0);SDL_UnlockMutex(lock);
  message("MIDI STOP");midi_clock_reset();
 }
}
/* GM-style note range 36..51 addresses the sixteen break slices. */
static void midi_message(uint8_t status_byte,uint8_t d1,uint8_t d2){
 unsigned command=status_byte&0xF0u;
 if(command==0x90u||command==0x80u){
  if(d1<36u||d1>51u)return;
  unsigned slice=(unsigned)d1-36u;
  uint16_t mask=(uint16_t)(1u<<slice);
  int down=command==0x90u&&d2!=0u;
  if(down){if(!(midi_held&mask)){midi_held|=mask;slice_action((int)slice,1);}}
  else if(midi_held&mask){midi_held&=(uint16_t)~mask;slice_action((int)slice,0);}
 }
}
static void midi_byte(uint8_t byte){
 if(byte>=0xF8u){midi_realtime(byte);return;}
 if(byte&0x80u){
  midi_have=0;midi_status=byte;
  if(byte>=0xF0u){midi_needed=0;midi_status=0;return;}
  unsigned command=byte&0xF0u;
  midi_needed=(command==0xC0u||command==0xD0u)?1u:2u;
  return;
 }
 if(!midi_status||!midi_needed)return;
 midi_data[midi_have++]=byte;
 if(midi_have>=midi_needed){
  midi_message(midi_status,midi_data[0],midi_needed==2u?midi_data[1]:0u);
  midi_have=0;
 }
}
static int midi_open_device(const char *path){
 int fd=open(path,O_RDONLY|O_NONBLOCK);
 if(fd<0)return -1;
 midi_fd=fd;midi_status=0;midi_have=0;midi_needed=0;midi_clock_reset();
 snprintf(status,sizeof status,"MIDI IN %.120s",path);
 return 0;
}
static void midi_init(void){
 midi_clock_frequency=SDL_GetPerformanceFrequency();
 const char *configured=getenv("CHOPPAH_MIDI_DEVICE");
 if(configured&&configured[0]){
  if(midi_open_device(configured)<0)message("MIDI device unavailable");
  return;
 }
 DIR *d=opendir("/dev/snd");
 if(!d)return;
 struct dirent *entry;char path[PATH_CAP];
 while((entry=readdir(d))){
  if(strncmp(entry->d_name,"midiC",5)!=0||!strchr(entry->d_name,'D'))continue;
  int n=snprintf(path,sizeof path,"/dev/snd/%s",entry->d_name);
  if(n>0&&(size_t)n<sizeof path&&midi_open_device(path)==0)break;
 }
 closedir(d);
}
static void midi_poll(void){
 if(midi_fd<0)return;
 uint8_t bytes[128];
 ssize_t n=read(midi_fd,bytes,sizeof bytes);
 if(n>0){for(ssize_t i=0;i<n;i++)midi_byte(bytes[i]);return;}
 if(n==0||(n<0&&errno!=EAGAIN&&errno!=EWOULDBLOCK&&errno!=EINTR)){
  close(midi_fd);midi_fd=-1;midi_release_notes();midi_clock_reset();message("MIDI disconnected");
 }
}
static void midi_shutdown(void){
 if(midi_fd>=0){close(midi_fd);midi_fd=-1;}
 midi_release_notes();
}
static int midi_self_test(void){
 midi_held=0;playing=0;midi_status=0;midi_have=0;midi_needed=0;
 midi_byte(0x90u);midi_byte(36u);midi_byte(0xF8u);midi_byte(100u);
 midi_byte(37u);midi_byte(100u);
 if((midi_held&3u)!=3u)return 0;
 midi_byte(0x80u);midi_byte(36u);midi_byte(0u);midi_byte(37u);midi_byte(0u);
 if(midi_held!=0u)return 0;
 midi_byte(0x90u);midi_byte(51u);midi_byte(127u);
 if(!(midi_held&0x8000u))return 0;
 midi_byte(0x90u);midi_byte(51u);midi_byte(0u);
 if(midi_held!=0u)return 0;
 midi_byte(0xFAu);if(!playing)return 0;
 midi_byte(0xFBu);if(!playing)return 0;
 midi_byte(0x90u);midi_byte(36u);midi_byte(100u);
 midi_byte(0xFCu);if(playing||midi_held)return 0;
 return 1;
}

static void seq_read(unsigned i,brk_step_t *step){SDL_LockMutex(lock);brk_step_get_ctx(engine,i,step);SDL_UnlockMutex(lock);}
static void seq_write(unsigned i,const brk_step_t *step){SDL_LockMutex(lock);brk_step_set_ctx(engine,i,step);SDL_UnlockMutex(lock);}
static void seq_select(int direction){seq_selected=(seq_selected+BRK_STEPS_PER_BAR+(direction>0?1:BRK_STEPS_PER_BAR-1))%BRK_STEPS_PER_BAR;}
static void seq_toggle(void){brk_step_t st;seq_read(seq_selected,&st);st.on=(uint8_t)!st.on;if(st.on){if(!st.ratchet)st.ratchet=1;if(!st.prob)st.prob=100;}seq_write(seq_selected,&st);}
static void seq_slice(int direction){brk_step_t st;seq_read(seq_selected,&st);int slice=st.slice;if(slice<0)slice=direction>0?0:15;else slice=(slice+16+(direction>0?1:15))%16;st.slice=(int8_t)slice;st.on=1;if(!st.ratchet)st.ratchet=1;if(!st.prob)st.prob=100;seq_write(seq_selected,&st);}
static void seq_set_slice(unsigned slice){brk_step_t st;seq_read(seq_selected,&st);st.slice=(int8_t)(slice%16u);st.on=1;if(!st.ratchet)st.ratchet=1;if(!st.prob)st.prob=100;seq_write(seq_selected,&st);}
static void seq_ratchet(void){brk_step_t st;seq_read(seq_selected,&st);st.ratchet=(uint8_t)(st.ratchet>=4u?1u:st.ratchet+1u);seq_write(seq_selected,&st);}
static void seq_probability(void){static const uint8_t p[]={100,75,50,25,0};brk_step_t st;seq_read(seq_selected,&st);unsigned i=0;while(i<4u&&st.prob!=p[i])i++;st.prob=p[(i+1u)%5u];seq_write(seq_selected,&st);}
static void seq_pitch(int direction){brk_step_t st;seq_read(seq_selected,&st);int pitch=st.pitch+direction;if(pitch< -12)pitch=-12;if(pitch>12)pitch=12;st.pitch=(int8_t)pitch;seq_write(seq_selected,&st);}
static void seq_init(void){SDL_LockMutex(lock);for(unsigned i=0;i<BRK_STEPS_PER_BAR;i++){brk_step_t st;brk_step_get_ctx(engine,i,&st);if(!st.ratchet)st.ratchet=1;if(!st.prob)st.prob=100;brk_step_set_ctx(engine,i,&st);}SDL_UnlockMutex(lock);}
static void browse(int direction){if(!nfiles)return;selected=(selected+nfiles+(direction>0?1:nfiles-1))%nfiles;snprintf(status,sizeof status,"Sample %u/%u: %.110s",selected+1,nfiles,files[selected].name);}
static int pad_for_key(SDL_Keycode k){switch(k){case SDLK_q:return 0;case SDLK_w:return 1;case SDLK_e:return 2;case SDLK_r:return 3;default:return -1;}}
static void action(SDL_Keycode k){
 if(k==SDLK_ESCAPE)running=0;
 else if(k==SDLK_F5)save_state();
 else if(k==SDLK_F9)load_state();
 else if(k==SDLK_f){show_screen(active_screen==BOY_SCREEN_FX_CHAIN?BOY_SCREEN_PERFORMANCE:BOY_SCREEN_FX_CHAIN);}
 else if(k==SDLK_s){show_screen(active_screen==BOY_SCREEN_SEQUENCER?BOY_SCREEN_PERFORMANCE:BOY_SCREEN_SEQUENCER);}
 else if(k==SDLK_c){show_screen(active_screen==BOY_SCREEN_SLICE_EDITOR?BOY_SCREEN_PERFORMANCE:BOY_SCREEN_SLICE_EDITOR);}
 else if(k==SDLK_SPACE){playing=!playing;SDL_LockMutex(lock);brk_play_ctx(engine,playing);SDL_UnlockMutex(lock);message(playing?"Playing":"Stopped");}
 else if(k==SDLK_m)record_toggle();
 else if(slice_page){
  if(k==SDLK_LEFT||k==SDLK_LEFTBRACKET)slice_boundary_select(-1);
  else if(k==SDLK_RIGHT||k==SDLK_RIGHTBRACKET)slice_boundary_select(1);
  else if(k==SDLK_UP)slice_boundary_move(1,0);
  else if(k==SDLK_DOWN)slice_boundary_move(-1,0);
  else if(k==SDLK_PAGEUP)slice_boundary_move(1,1);
  else if(k==SDLK_PAGEDOWN)slice_boundary_move(-1,1);
 }
 else if(fx_page){
  if(k==SDLK_LEFT||k==SDLK_DOWN||k==SDLK_LEFTBRACKET)fx_select(-1);
  else if(k==SDLK_RIGHT||k==SDLK_UP||k==SDLK_RIGHTBRACKET)fx_select(1);
  else if(k>=SDLK_1&&k<=SDLK_6){fx_selected=(unsigned)(k-SDLK_1);fx_commit();}
  else if(k==SDLK_e)fx_cycle_type();
  else if(k==SDLK_t)fx_toggle();
  else if(k==SDLK_COMMA)fx_mix(-0.05f);
  else if(k==SDLK_PERIOD)fx_mix(0.05f);
  else if(k==SDLK_v)fx_wet(-0.05f);
  else if(k==SDLK_w)fx_wet(0.05f);
 }
 else if(seq_page){
  if(k==SDLK_LEFT||k==SDLK_LEFTBRACKET)seq_select(-1);
  else if(k==SDLK_RIGHT||k==SDLK_RIGHTBRACKET)seq_select(1);
  else if(k==SDLK_UP)seq_slice(1);
  else if(k==SDLK_DOWN)seq_slice(-1);
  else if(k==SDLK_RETURN||k==SDLK_a)seq_toggle();
  else if(k==SDLK_r)seq_ratchet();
  else if(k==SDLK_p)seq_probability();
  else if(k==SDLK_z)seq_pitch(-1);
  else if(k==SDLK_x)seq_pitch(1);
  else if(k>=SDLK_1&&k<=SDLK_8)seq_set_slice((unsigned)(k-SDLK_1));
 }
 else if(pad_for_key(k)>=0)fx_pad_action((unsigned)pad_for_key(k),1);
 else if(k==SDLK_LEFT||k==SDLK_UP){browse(-1);}
 else if(k==SDLK_RIGHT||k==SDLK_DOWN){browse(1);}
 else if(k==SDLK_RETURN||k==SDLK_z){if(nfiles)load_wav(files[selected].path);}
 else if(k>=SDLK_1&&k<=SDLK_8){slice_action((int)(k-SDLK_1),1);}
 else if(k==SDLK_MINUS||k==SDLK_EQUALS){bpm+=k==SDLK_EQUALS?1:-1;if(bpm<60)bpm=60;if(bpm>200)bpm=200;SDL_LockMutex(lock);brk_tempo_ctx(engine,bpm);brk_fx_tempo_ctx(fx,bpm);SDL_UnlockMutex(lock);}
}
int main(int argc,char**argv){
 int smoke=argc>1&&!strcmp(argv[1],"--smoke");
 int capture=argc>1&&!strcmp(argv[1],"--capture-screenshots");
 const char *capture_dir=capture&&argc>2?argv[2]:NULL;
 int scan_only=argc>1&&!strcmp(argv[1],"--scan-samples");
 int midi_smoke=argc>1&&!strcmp(argv[1],"--midi-smoke");
 int record_smoke=argc>1&&!strcmp(argv[1],"--record-smoke");
 const char *env_samples=getenv("CHOPPAH_SAMPLES"),*env_data=getenv("CHOPPAH_DATA");
 int path_len;
 if(env_samples&&env_samples[0]){path_len=snprintf(sample_dir,sizeof sample_dir,"%s",env_samples);if(path_len<0||(size_t)path_len>=sizeof sample_dir){fputs("sample path too long\n",stderr);return 1;}}
 if(env_data&&env_data[0]){path_len=snprintf(data_dir,sizeof data_dir,"%s",env_data);if(path_len<0||(size_t)path_len>=sizeof data_dir){fputs("data path too long\n",stderr);return 1;}}
 if(capture&&!capture_dir){fputs("usage: --capture-screenshots DIRECTORY\n",stderr);return 2;}
 if(argc>1&&!smoke&&!scan_only&&!midi_smoke&&!record_smoke&&!capture){path_len=snprintf(sample_dir,sizeof sample_dir,"%s",argv[1]);if(path_len<0||(size_t)path_len>=sizeof sample_dir){fputs("sample path too long\n",stderr);return 1;}}
 if(scan_only){scan();for(unsigned i=0;i<nfiles;i++)puts(files[i].name);return nfiles?0:1;}
 size_t eb=brk_engine_context_size(),ea=brk_engine_context_alignment(),fb=brk_fx_context_size(),fa=brk_fx_context_alignment();
 if(!eb||!fb||!ea||!fa||eb>SIZE_MAX-(ea-1u)||fb>SIZE_MAX-(fa-1u)){fputs("invalid engine context layout\n",stderr);return 1;}
 engine_mem=malloc(eb+ea-1u);fx_mem=malloc(fb+fa-1u);fx_pool_mem=calloc(BRK_FX_POOL_ST,BRK_PAD_ST_BYTES);dub_mem=(int16_t*)calloc(65536u,sizeof(int16_t));if(!engine_mem||!fx_mem||!fx_pool_mem||!dub_mem){fputs("engine allocation failed\n",stderr);return 1;}
 engine=brk_engine_context_init(align_pointer(engine_mem,ea),eb);fx=brk_fx_context_init(align_pointer(fx_mem,fa),fb);if(!engine||!fx){fputs("engine init failed\n",stderr);return 1;}
 if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMECONTROLLER|SDL_INIT_EVENTS)){fprintf(stderr,"SDL: %s\n",SDL_GetError());return 1;}
 lock=SDL_CreateMutex();fx_init();seq_init();
 if(midi_smoke){int ok=midi_self_test();puts(ok?"MIDI parser smoke passed":"MIDI parser smoke failed");SDL_DestroyMutex(lock);SDL_Quit();free(dub_mem);free(fx_pool_mem);free(engine_mem);free(fx_mem);return ok?0:1;}
 if(SDL_NumJoysticks()>0&&SDL_IsGameController(0))controller=SDL_GameControllerOpen(0);win=SDL_CreateWindow("CHOPPAH BOY",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,720,720,SDL_WINDOW_SHOWN|SDL_WINDOW_RESIZABLE);
 if(!win){fprintf(stderr,"window: %s\n",SDL_GetError());return 1;}ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);if(!ren)ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_SOFTWARE);
 if(!ren){fprintf(stderr,"renderer: %s\n",SDL_GetError());return 1;}
 SDL_AudioSpec want,have;SDL_zero(want);want.freq=44100;want.format=AUDIO_S16SYS;want.channels=2;want.samples=512;want.callback=audio_cb;
 audio=SDL_OpenAudioDevice(NULL,0,&want,&have,0);if(!audio){fprintf(stderr,"audio: %s\n",SDL_GetError());return 1;}
 if(record_smoke){int ok=record_self_test();puts(ok?"WAV recorder smoke passed":"WAV recorder smoke failed");SDL_CloseAudioDevice(audio);if(controller)SDL_GameControllerClose(controller);SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_DestroyMutex(lock);SDL_Quit();free(dub_mem);free(fx_pool_mem);free(engine_mem);free(fx_mem);return ok?0:1;}
 scan();
 if(capture){
  if(mkdir(capture_dir,0755)<0&&errno!=EEXIST){perror("screenshot directory");return 1;}
  if(!nfiles||load_wav(files[0].path)<0){fputs("screenshot capture needs at least one readable WAV sample\n",stderr);return 1;}
  bpm=128.0f;
  for(unsigned i=0;i<BRK_STEPS_PER_BAR;i++){
   brk_step_t step;memset(&step,0,sizeof step);step.slice=(int8_t)(i%16u);
   step.on=(uint8_t)(i%4u==0u||i==6u||i==14u);step.ratchet=(uint8_t)(i==6u?3u:1u);
   step.prob=(uint8_t)(i==14u?75u:100u);step.pitch=(int8_t)(i==6u?-2:0);brk_step_set_ctx(engine,i,&step);
  }
  message("READY TO CHOP");
  int failed=0;FILE *manifest=NULL;char manifest_path[PATH_CAP];
  int manifest_len=snprintf(manifest_path,sizeof manifest_path,"%s/screens.tsv",capture_dir);
  if(manifest_len<=0||(size_t)manifest_len>=sizeof manifest_path)failed=1;
  else manifest=fopen(manifest_path,"w");
  if(!manifest)failed=1;
  for(unsigned i=0;i<BOY_SCREEN_COUNT;i++){
   const boy_screen_t *screen=&boy_screens[i];
   show_screen(screen->id);
   if(screen->id==BOY_SCREEN_FX_CHAIN)fx_selected=1u;
   else if(screen->id==BOY_SCREEN_SEQUENCER)seq_selected=4u;
   else if(screen->id==BOY_SCREEN_SLICE_EDITOR)slice_selected=5u;
   if(manifest)fprintf(manifest,"%s\\t%s\\n",screen->slug,screen->title);
   if(capture_screen(capture_dir,screen->slug)<0)failed=1;
  }
  if(manifest)fclose(manifest);
  if(failed)fputs("one or more screenshots could not be saved\n",stderr);
  SDL_CloseAudioDevice(audio);if(controller)SDL_GameControllerClose(controller);
  SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_DestroyMutex(lock);SDL_Quit();
  free(pcm);free(dub_mem);free(fx_pool_mem);free(engine_mem);free(fx_mem);return failed?1:0;
 }
 load_state();midi_init();SDL_PauseAudioDevice(audio,0);
 while(running){
  SDL_Event e;
  while(SDL_PollEvent(&e)){
   if(e.type==SDL_QUIT)running=0;
   else if(e.type==SDL_KEYDOWN&&!e.key.repeat)action(e.key.keysym.sym);
   else if(e.type==SDL_KEYUP){
    if(!seq_page&&e.key.keysym.sym>=SDLK_1&&e.key.keysym.sym<=SDLK_8)slice_action((int)(e.key.keysym.sym-SDLK_1),0);
    else if(pad_for_key(e.key.keysym.sym)>=0)fx_pad_action((unsigned)pad_for_key(e.key.keysym.sym),0);
   }
   else if(e.type==SDL_CONTROLLERBUTTONDOWN||e.type==SDL_CONTROLLERBUTTONUP){
    int down=e.type==SDL_CONTROLLERBUTTONDOWN;uint8_t button=e.cbutton.button;
    switch(button){
     case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:lower_pads=down;break;
     case SDL_CONTROLLER_BUTTON_LEFTSTICK:if(down){if(slice_page){show_screen(BOY_SCREEN_PERFORMANCE);}else if(upper_slices){show_screen(BOY_SCREEN_SLICE_EDITOR);}else{show_screen(active_screen==BOY_SCREEN_FX_CHAIN?BOY_SCREEN_PERFORMANCE:BOY_SCREEN_FX_CHAIN);}}break;
     case SDL_CONTROLLER_BUTTON_RIGHTSTICK:if(down){show_screen(active_screen==BOY_SCREEN_SEQUENCER?BOY_SCREEN_PERFORMANCE:BOY_SCREEN_SEQUENCER);}break;
     case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:upper_slices=down;break;
     case SDL_CONTROLLER_BUTTON_START:if(down)action(SDLK_SPACE);break;
     case SDL_CONTROLLER_BUTTON_GUIDE:if(down)action(SDLK_ESCAPE);break;
     case SDL_CONTROLLER_BUTTON_BACK:if(down){if(lower_pads)record_toggle();else action(SDLK_RETURN);}break;
     case SDL_CONTROLLER_BUTTON_DPAD_LEFT:if(fx_page){if(down)fx_select(-1);}else if(seq_page){if(down)seq_select(-1);}else if(slice_page){if(down)slice_boundary_select(-1);}else slice_action((upper_slices?8:0)+0,down);break;
     case SDL_CONTROLLER_BUTTON_DPAD_UP:if(fx_page){if(down)fx_mix(0.05f);}else if(seq_page){if(down)seq_slice(1);}else if(slice_page){if(down)slice_boundary_move(1,upper_slices);}else slice_action((upper_slices?8:0)+1,down);break;
     case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:if(fx_page){if(down)fx_select(1);}else if(seq_page){if(down)seq_select(1);}else if(slice_page){if(down)slice_boundary_select(1);}else slice_action((upper_slices?8:0)+2,down);break;
     case SDL_CONTROLLER_BUTTON_DPAD_DOWN:if(fx_page){if(down)fx_mix(-0.05f);}else if(seq_page){if(down)seq_slice(-1);}else if(slice_page){if(down)slice_boundary_move(-1,upper_slices);}else slice_action((upper_slices?8:0)+3,down);break;
     case SDL_CONTROLLER_BUTTON_Y:if(pad_held[3]||lower_pads)fx_pad_action(3u,down);else if(fx_page){if(down)fx_wet(0.05f);}else if(seq_page){if(down)seq_pitch(1);}else slice_action((upper_slices?8:0)+4,down);break;
     case SDL_CONTROLLER_BUTTON_X:if(pad_held[2]||lower_pads)fx_pad_action(2u,down);else if(fx_page){if(down)fx_wet(-0.05f);}else if(seq_page){if(down)seq_probability();}else slice_action((upper_slices?8:0)+5,down);break;
     case SDL_CONTROLLER_BUTTON_A:if(pad_held[0]||lower_pads)fx_pad_action(0u,down);else if(fx_page){if(down)fx_toggle();}else if(seq_page){if(down)seq_toggle();}else slice_action((upper_slices?8:0)+6,down);break;
     case SDL_CONTROLLER_BUTTON_B:if(pad_held[1]||lower_pads)fx_pad_action(1u,down);else if(fx_page){if(down)fx_cycle_type();}else if(seq_page){if(down)seq_ratchet();}else slice_action((upper_slices?8:0)+7,down);break;
    }
   }
   else if(e.type==SDL_CONTROLLERAXISMOTION){
    if(e.caxis.axis==SDL_CONTROLLER_AXIS_LEFTX){int v=e.caxis.value;if(fx_page){if(v>16000&&axis_x<=16000)fx_select(1);else if(v< -16000&&axis_x>=-16000)fx_select(-1);}else if(seq_page){if(v>16000&&axis_x<=16000)seq_select(1);else if(v< -16000&&axis_x>=-16000)seq_select(-1);}else{if(v>16000&&axis_x<=16000)browse(1);else if(v< -16000&&axis_x>=-16000)browse(-1);}axis_x=v;}
    else if(e.caxis.axis==SDL_CONTROLLER_AXIS_LEFTY){int v=e.caxis.value;if(fx_page){if(v>16000&&axis_y<=16000)fx_mix(-0.05f);else if(v< -16000&&axis_y>=-16000)fx_mix(0.05f);}else if(seq_page){if(v>16000&&axis_y<=16000)seq_slice(-1);else if(v< -16000&&axis_y>=-16000)seq_slice(1);}else{if(v>16000&&axis_y<=16000)browse(1);else if(v< -16000&&axis_y>=-16000)browse(-1);}axis_y=v;}
   }
  }
  midi_poll();record_drain();draw();SDL_Delay(8);if(smoke)running=0;
 }
 record_stop();save_state();midi_shutdown();SDL_Delay(30);SDL_PauseAudioDevice(audio,1);SDL_CloseAudioDevice(audio);if(controller)SDL_GameControllerClose(controller);SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_DestroyMutex(lock);SDL_Quit();free(pcm);free(dub_mem);free(fx_pool_mem);free(engine_mem);free(fx_mem);return 0;
}

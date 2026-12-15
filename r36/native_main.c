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
#include "app/sample_browser.inc"
#include "app/audio_callback.inc"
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
#include "app/ui_render.inc"
#include "app/fx_setup.inc"
#include "app/session_recording.inc"
#include "app/fx_controls.inc"
#include "app/midi.inc"

#include "app/sequencer.inc"
#include "app/input.inc"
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
   if(manifest)fprintf(manifest,"%s\t%s\n",screen->slug,screen->title);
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

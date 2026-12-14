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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <dirent.h>

#define BLOCK 256u
#define MAX_FILES 512u
#define PATH_CAP 1024u
typedef struct { char path[PATH_CAP], name[256]; } sample_file_t;
static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_AudioDeviceID audio;
static SDL_GameController *controller;
static int upper_slices;
static SDL_mutex *lock;
static brk_engine_context_t *engine;
static brk_fx_context_t *fx;
static void *engine_mem, *fx_mem;
static int16_t *pcm;
static brk_break_t bank;
static sample_file_t files[MAX_FILES];
static unsigned nfiles, selected;
static char sample_dir[PATH_CAP]="samples", status[160]="Add PCM WAV files to ./samples";
static float bpm=120.0f;
static int running=1, playing;

static void message(const char *s){snprintf(status,sizeof status,"%s",s);}
static int suffix(const char *s,const char *x){size_t a=strlen(s),b=strlen(x);return a>=b&&!strcasecmp(s+a-b,x);}
static void scan(void){
 DIR *d=opendir(sample_dir);struct dirent *e;nfiles=0;
 if(!d){message("Create ./samples and add PCM WAV files");return;}
 while((e=readdir(d))&&nfiles<MAX_FILES){if(e->d_name[0]=='.'||!suffix(e->d_name,".wav"))continue;
  snprintf(files[nfiles].name,sizeof files[nfiles].name,"%s",e->d_name);
  snprintf(files[nfiles].path,sizeof files[nfiles].path,"%s/%s",sample_dir,e->d_name);nfiles++;}
 closedir(d);selected=0;message(nfiles?"Choose a WAV and press A / Enter":"No WAV files found in ./samples");
}
static int compare_files(const void *a,const void *b)
{
 const sample_file_t *x=(const sample_file_t*)a,*y=(const sample_file_t*)b;
 return strcasecmp(x->name,y->name);
}
static void scan(void){
 DIR *d=opendir(sample_dir);struct dirent *e;nfiles=0;
 if(!d){message("Create ./samples and add WAV files");return;}
 while((e=readdir(d))&&nfiles<MAX_FILES){if(e->d_name[0]=='.'||!suffix(e->d_name,".wav"))continue;
  snprintf(files[nfiles].name,sizeof files[nfiles].name,"%s",e->d_name);
  snprintf(files[nfiles].path,sizeof files[nfiles].path,"%s/%s",sample_dir,e->d_name);nfiles++;}
 closedir(d);qsort(files,nfiles,sizeof files[0],compare_files);selected=0;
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
 free(pcm);pcm=next;memset(&bank,0,sizeof bank);
 bank.pcm=pcm;bank.len=frames;bank.rate=44100u;bank.bpm_x100=(uint32_t)(bpm*100.0f);
 float bars_f=((float)frames*bpm)/(44100.0f*240.0f);
 uint32_t bars=(uint32_t)(bars_f+0.5f);if(bars<1u)bars=1u;if(bars>4u)bars=4u;bank.bars=bars;
 bank.nslices=16u;for(uint32_t i=0;i<=16u;i++)bank.slice[i]=(uint32_t)(((uint64_t)frames*i)/16u);
 const char*n=strrchr(path,'/');n=n?n+1:path;snprintf(bank.name,sizeof bank.name,"%.12s",n);
 SDL_LockMutex(lock);brk_set_break_ctx(engine,&bank);brk_tempo_ctx(engine,bpm);SDL_UnlockMutex(lock);
 snprintf(status,sizeof status,"Loaded %.120s",n);return 0;
}
static void audio_cb(void*u,Uint8*stream,int bytes){
 (void)u;int16_t*out=(int16_t*)stream;unsigned frames=(unsigned)bytes/4,done=0;
 while(done<frames){unsigned n=frames-done;if(n>BLOCK)n=BLOCK;float mono[BLOCK],l[BLOCK],r[BLOCK];
  SDL_LockMutex(lock);brk_engine_context_render(engine,mono,n);brk_fx_process_ctx(fx,mono,NULL,NULL,NULL,NULL,l,r,n,0);SDL_UnlockMutex(lock);
  for(unsigned i=0;i<n;i++){float a=l[i],b=r[i];if(a>1)a=1;if(a< -1)a=-1;if(b>1)b=1;if(b< -1)b=-1;out[(done+i)*2]=(int16_t)(a*32767);out[(done+i)*2+1]=(int16_t)(b*32767);}done+=n;
 }
}
static void draw(void){
 int w,h;char title[320];brk_status_t state;SDL_LockMutex(lock);brk_status_ctx(engine,&state);SDL_UnlockMutex(lock);
 if(nfiles)snprintf(title,sizeof title,"CHOPPAH BOY | %s | %.1f BPM | %s",files[selected].name,bpm,status);else snprintf(title,sizeof title,"CHOPPAH BOY | %.1f BPM | %s",bpm,status);SDL_SetWindowTitle(win,title);
 SDL_GetRendererOutputSize(ren,&w,&h);SDL_SetRenderDrawColor(ren,22,19,18,255);SDL_RenderClear(ren);
 SDL_SetRenderDrawColor(ren,42,34,30,255);SDL_Rect head={0,0,w,64};SDL_RenderFillRect(ren,&head);
 SDL_SetRenderDrawColor(ren,230,164,70,255);SDL_Rect mark={22,22,12,20};SDL_RenderFillRect(ren,&mark);
 int m=24,g=8,c=(w-2*m-3*g)/4,top=h/3;
 for(int i=0;i<16;i++){SDL_Rect q={m+(i%4)*(c+g),top+(i/4)*(c/2+g),c,c/2};SDL_SetRenderDrawColor(ren,i==state.slice?230:70,i==state.slice?164:78,i==state.slice?70:72,255);SDL_RenderFillRect(ren,&q);}
 SDL_RenderPresent(ren);
}
static void slice_action(int slice,int down){SDL_LockMutex(lock);brk_key_ctx(engine,slice,down);SDL_UnlockMutex(lock);}
static void action(SDL_Keycode k){
 if(k==SDLK_ESCAPE||k==SDLK_q)running=0;
 else if(k==SDLK_SPACE){playing=!playing;SDL_LockMutex(lock);brk_play_ctx(engine,playing);SDL_UnlockMutex(lock);message(playing?"Playing":"Stopped");}
 else if(k==SDLK_LEFT||k==SDLK_UP){if(nfiles)selected=(selected+nfiles-1)%nfiles;}
 else if(k==SDLK_RIGHT||k==SDLK_DOWN){if(nfiles)selected=(selected+1)%nfiles;}
 else if(k==SDLK_RETURN||k==SDLK_z){if(nfiles)load_wav(files[selected].path);}
 else if(k>=SDLK_1&&k<=SDLK_8){slice_action((int)(k-SDLK_1),1);}
 else if(k==SDLK_MINUS||k==SDLK_EQUALS){bpm+=k==SDLK_EQUALS?1:-1;if(bpm<60)bpm=60;if(bpm>200)bpm=200;SDL_LockMutex(lock);brk_tempo_ctx(engine,bpm);brk_fx_tempo_ctx(fx,bpm);SDL_UnlockMutex(lock);}
}
int main(int argc,char**argv){
 int smoke=argc>1&&!strcmp(argv[1],"--smoke");
 if(argc>1&&!smoke)snprintf(sample_dir,sizeof sample_dir,"%s",argv[1]);
 size_t eb=brk_engine_context_size(),ea=brk_engine_context_alignment(),fb=brk_fx_context_size();
 engine_mem=malloc(eb+ea);fx_mem=malloc(fb+8);if(!engine_mem||!fx_mem){fputs("engine allocation failed\n",stderr);return 1;}
 uintptr_t ep=((uintptr_t)engine_mem+ea-1)&~(uintptr_t)(ea-1),fp=((uintptr_t)fx_mem+7)&~(uintptr_t)7;
 engine=brk_engine_context_init((void*)ep,eb);fx=brk_fx_context_init((void*)fp,fb);if(!engine||!fx){fputs("engine init failed\n",stderr);return 1;}
 if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMECONTROLLER|SDL_INIT_EVENTS)){fprintf(stderr,"SDL: %s\n",SDL_GetError());return 1;}
 lock=SDL_CreateMutex();if(SDL_NumJoysticks()>0&&SDL_IsGameController(0))controller=SDL_GameControllerOpen(0);win=SDL_CreateWindow("CHOPPAH BOY",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,720,720,SDL_WINDOW_SHOWN|SDL_WINDOW_RESIZABLE);
 if(!win){fprintf(stderr,"window: %s\n",SDL_GetError());return 1;}ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);if(!ren)ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_SOFTWARE);
 if(!ren){fprintf(stderr,"renderer: %s\n",SDL_GetError());return 1;}
 SDL_AudioSpec want,have;SDL_zero(want);want.freq=44100;want.format=AUDIO_S16SYS;want.channels=2;want.samples=512;want.callback=audio_cb;
 audio=SDL_OpenAudioDevice(NULL,0,&want,&have,0);if(!audio){fprintf(stderr,"audio: %s\n",SDL_GetError());return 1;}
 scan();SDL_PauseAudioDevice(audio,0);
 while(running){SDL_Event e;while(SDL_PollEvent(&e)){if(e.type==SDL_QUIT)running=0;else if(e.type==SDL_KEYDOWN&&!e.key.repeat)action(e.key.keysym.sym);else if(e.type==SDL_KEYUP&&e.key.keysym.sym>=SDLK_1&&e.key.keysym.sym<=SDLK_8)slice_action((int)(e.key.keysym.sym-SDLK_1),0);else if(e.type==SDL_CONTROLLERBUTTONDOWN||e.type==SDL_CONTROLLERBUTTONUP){int down=e.type==SDL_CONTROLLERBUTTONDOWN;switch(e.cbutton.button){case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:upper_slices=down;break;case SDL_CONTROLLER_BUTTON_START:if(down)action(SDLK_SPACE);break;case SDL_CONTROLLER_BUTTON_BACK:if(down)action(SDLK_RETURN);break;case SDL_CONTROLLER_BUTTON_B:slice_action((upper_slices?8:0)+7,down);break;case SDL_CONTROLLER_BUTTON_DPAD_LEFT:slice_action((upper_slices?8:0)+0,down);break;case SDL_CONTROLLER_BUTTON_DPAD_UP:slice_action((upper_slices?8:0)+1,down);break;case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:slice_action((upper_slices?8:0)+2,down);break;case SDL_CONTROLLER_BUTTON_DPAD_DOWN:slice_action((upper_slices?8:0)+3,down);break;case SDL_CONTROLLER_BUTTON_Y:slice_action((upper_slices?8:0)+4,down);break;case SDL_CONTROLLER_BUTTON_X:slice_action((upper_slices?8:0)+5,down);break;case SDL_CONTROLLER_BUTTON_A:slice_action((upper_slices?8:0)+6,down);break;}}}draw();SDL_Delay(8);if(smoke)running=0;}
 SDL_Delay(30);SDL_PauseAudioDevice(audio,1);SDL_CloseAudioDevice(audio);if(controller)SDL_GameControllerClose(controller);SDL_DestroyRenderer(ren);SDL_DestroyWindow(win);SDL_DestroyMutex(lock);SDL_Quit();free(pcm);free(engine_mem);free(fx_mem);return 0;
}

/* SPDX-License-Identifier: MPL-2.0 */
/* Private sample browser implementation fragment; included by native_main.c. */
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
 message(nfiles?"Choose a WAV and press A / Enter":"Put WAV files in the samples folder");
}
/* What a sample says about its own tempo: whole bars (1..4, the engine's limit), the tempo it was played at, and how
 * many frames those bars take. A file of 8 bars, or a longer one, gives its first four. */
typedef struct { float bpm; uint32_t bars, frames; int guessed; } sample_tempo_t;
/* The last number in the file name that can be a tempo ("cw_amen04_170.wav": 170), 0 when there is none. */
static float tempo_in_name(const char *name){
 float found=0.0f;
 for(const char *p=name;*p;){
  if(!isdigit((unsigned char)*p)){p++;continue;}
  char *end;long value=strtol(p,&end,10);
  if(value>=60&&value<=200)found=(float)value;
  p=end;
 }
 return found;
}
static sample_tempo_t sample_tempo(const char *name,uint32_t frames){
 static const unsigned bar_counts[]={2u,4u,1u,8u};
 sample_tempo_t t={0.0f,0u,frames,0};
 const double seconds=(double)frames/44100.0;const float named=tempo_in_name(name);
 if(named>0.0f)for(unsigned i=0;i<4u&&!t.bars;i++){      /* the name, when the length agrees with it */
  double length_bpm=240.0*bar_counts[i]/seconds;
  if(fabs(length_bpm-named)<=named*0.03){t.bpm=(float)length_bpm;t.bars=bar_counts[i];}
 }
 if(!t.bars&&seconds<24.0)for(unsigned i=0;i<4u&&!t.bars;i++){   /* the length: a loop of whole bars */
  double length_bpm=240.0*bar_counts[i]/seconds;
  if(length_bpm>=85.0&&length_bpm<180.0){t.bpm=(float)length_bpm;t.bars=bar_counts[i];}
 }
 if(t.bars==8u){t.bars=4u;t.frames=frames/2u;}
 if(!t.bars){                                            /* not a loop: its first bars, at the name's tempo or 120 */
  t.bpm=named>0.0f?named:120.0f;t.guessed=1;
  const double bar=44100.0*240.0/t.bpm;
  t.bars=(uint32_t)((double)frames/bar);if(t.bars<1u)t.bars=1u;if(t.bars>4u)t.bars=4u;
  if((double)frames>bar*t.bars)t.frames=(uint32_t)(bar*t.bars);
 }
 return t;
}
/* SDL decodes supported WAV encodings; convert once to the engine's mono 44.1 kHz PCM format. */
/* keep_tempo: a restored session brings its own. While playing, the tempo that is on stays. */
static int load_wav(const char *path,int keep_tempo){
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
 const char*n=strrchr(path,'/');n=n?n+1:path;
 const sample_tempo_t tempo=sample_tempo(n,frames);frames=tempo.frames;
 int16_t *old_pcm=pcm;pcm=next;memset(&bank,0,sizeof bank);
 for(uint32_t b=0;b<WAVE_BINS;b++){uint32_t lo=(uint32_t)(((uint64_t)b*frames)/WAVE_BINS),hi=(uint32_t)(((uint64_t)(b+1u)*frames)/WAVE_BINS);uint16_t peak=0;for(uint32_t i=lo;i<hi;i++){int v=pcm[i];if(v<0)v=-v;if(v>peak)peak=(uint16_t)v;}wave_peak[b]=peak;}
 bank.pcm=pcm;bank.len=frames;bank.rate=44100u;bank.bpm_x100=(uint32_t)(tempo.bpm*100.0f+0.5f);bank.bars=tempo.bars;
 bank.nslices=16u;for(uint32_t i=0;i<=16u;i++)bank.slice[i]=(uint32_t)(((uint64_t)frames*i)/16u);
 snprintf(bank.name,sizeof bank.name,"%.12s",n);
 const char *relative=path;size_t root_len=strlen(sample_dir);
 if(strncmp(path,sample_dir,root_len)==0&&path[root_len]=='/')relative=path+root_len+1u;
 while(*relative=='/')relative++;
 snprintf(loaded_sample,sizeof loaded_sample,"%s",relative);
 if(!playing&&!keep_tempo)bpm=tempo.bpm<60.0f?60.0f:tempo.bpm>200.0f?200.0f:tempo.bpm;
 SDL_LockMutex(lock);brk_set_break_ctx(engine,&bank);brk_tempo_ctx(engine,bpm);brk_fx_tempo_ctx(fx,bpm);SDL_UnlockMutex(lock);
 free(old_pcm);
 snprintf(status,sizeof status,"Loaded %.80s: %u bar%s at %.1f%s",n,(unsigned)tempo.bars,tempo.bars==1u?"":"s",tempo.bpm,tempo.guessed?" (guess)":"");return 0;
}

/* SPDX-License-Identifier: MPL-2.0 */
/* Private session recording implementation fragment; included by native_main.c. */
/* The session is session.bin. state.bin belongs to CHOPPAH BOY 0.5, which shares this folder: it holds that version's
 * whole memory (settings, patterns, the pack), so it is only ever read here, never written. */
static int data_file_path(char *path,size_t cap,const char *name){
 int n=snprintf(path,cap,"%s/%s",data_dir,name);return n>0&&(size_t)n<cap?0:-1;
}
static int state_file_path(char *path,size_t cap){
 if(mkdir(data_dir,0755)<0&&errno!=EEXIST)return -1;
 return data_file_path(path,cap,"session.bin");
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
static int read_state(const char *path,boy_state_t *st){        /* 1 read, 0 not there, -1 not a session of this version */
 FILE *fp=fopen(path,"rb");if(!fp)return errno==ENOENT?0:-1;
 size_t got=fread(st,1,sizeof *st,fp);int extra=fgetc(fp);int read_error=ferror(fp);fclose(fp);
 return got==sizeof *st&&extra==EOF&&!read_error&&memcmp(st->magic,"CHOPPAH",7)==0&&st->version==BOY_STATE_VERSION?1:-1;
}
static void load_state(void){
 boy_state_t st;char path[PATH_CAP],other[PATH_CAP];if(state_file_path(path,sizeof path)<0)return;
 int found=read_state(path,&st);
 if(found<0){                                             /* another version's, or damaged: put aside, not overwritten */
  if(data_file_path(other,sizeof other,"session.bin.old")==0&&rename(path,other)==0)message("Session not readable: kept as session.bin.old");
  else message("Session file is incompatible");
  return;
 }
 if(!found){                                              /* test builds of 0.6 kept their session in state.bin */
  if(data_file_path(other,sizeof other,"state.bin")<0)return;
  found=read_state(other,&st);
  if(found<=0){if(nfiles)message(found<0?"New session (0.5's is kept)":"New session");return;}
 }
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
 for(unsigned i=0;i<nfiles;i++)if(st.sample_name[0]&&strcmp(files[i].name,st.sample_name)==0){selected=i;load_wav(files[i].path,1);break;}
 if(bank.pcm&&st.slice[0]==0u&&st.slice[16]==bank.len){int valid=1;for(unsigned i=1;i<=16;i++)if(st.slice[i]<=st.slice[i-1]||st.slice[i]>bank.len)valid=0;if(valid){memcpy(bank.slice,st.slice,sizeof bank.slice);SDL_LockMutex(lock);brk_set_break_ctx(engine,&bank);SDL_UnlockMutex(lock);}}
 message("Session restored");
}

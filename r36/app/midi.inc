/* SPDX-License-Identifier: MPL-2.0 */
/* Private midi implementation fragment; included by native_main.c. */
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

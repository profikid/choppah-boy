/* SPDX-License-Identifier: MPL-2.0 */
/* Private behavior checks (--behavior-smoke, run in CI); included by native_main.c. They need an empty data folder and
 * a samples folder with test_170.wav, two bars at 170 BPM. */
static int check(int ok,const char *what){if(!ok)fprintf(stderr,"FAILED: %s\n",what);return !ok;}
static int near_to(float a,float b){return fabsf(a-b)<0.05f;}
static int tempo_is(const char *name,double seconds,float want,uint32_t bars){
 sample_tempo_t t=sample_tempo(name,(uint32_t)(seconds*44100.0+0.5));
 return fabsf(t.bpm-want)<0.2f&&t.bars==bars;
}
static void tap(uint8_t button){controller_button(button,1);controller_button(button,0);}
static long file_bytes(const char *path){FILE *fp=fopen(path,"rb");if(!fp)return -1;fseek(fp,0,SEEK_END);long n=ftell(fp);fclose(fp);return n;}
/* seconds from one start of the break to the next, through the engine */
static double loop_seconds(void){
 float out[64];brk_status_t s;long at=0,first=-1;float last=-1.0f;
 brk_play_ctx(engine,0);brk_play_ctx(engine,1);
 for(;at<44100L*20;at+=64){
  brk_engine_context_render(engine,out,64u);brk_status_ctx(engine,&s);
  if(s.pos<last-(float)bank.len*0.5f){if(first<0)first=at;else{brk_play_ctx(engine,0);return (double)(at-first)/44100.0;}}
  last=s.pos;
 }
 brk_play_ctx(engine,0);return 0.0;
}
static int behavior_self_test(void){
 int bad=0;char path[PATH_CAP];
 /* the sample's own tempo */
 bad+=check(tempo_is("cw_amen04_170.wav",480.0/170.0,170.0f,2u),"two bars, tempo in the name");
 bad+=check(tempo_is("the_winstons_amen_brother.wav",960.0/141.82,141.82f,4u),"four bars, from the length");
 bad+=check(tempo_is("loop.wav",240.0/120.0,120.0f,1u),"one bar, from the length");
 bad+=check(tempo_is("break_70.wav",480.0/70.0,70.0f,2u),"a slow name wins over the length's double");
 bad+=check(tempo_is("take 7.wav",480.0/170.0,170.0f,2u),"a number that is no tempo is ignored");
 bad+=check(tempo_is("eight_160.wav",1920.0/160.0,160.0f,4u),"eight bars give their first four");
 bad+=check(tempo_is("whole song.wav",200.0,120.0f,4u),"a song gives four bars, not the whole file");
 /* 0.5's state.bin is never written */
 mkdir(data_dir,0755);data_file_path(path,sizeof path,"state.bin");
 FILE *fp=fopen(path,"wb");if(fp){for(int i=0;i<433912;i++)fputc(i*7&255,fp);fclose(fp);}
 scan();load_state();save_state();load_state();
 bad+=check(file_bytes(path)==433912,"0.5's state.bin is left alone");
 state_file_path(path,sizeof path);
 bad+=check(file_bytes(path)==(long)sizeof(boy_state_t),"the session goes to session.bin");
 fp=fopen(path,"wb");if(fp){fputs("damaged",fp);fclose(fp);}
 load_state();save_state();data_file_path(path,sizeof path,"session.bin.old");
 bad+=check(file_bytes(path)==7,"an unreadable session is put aside");
 /* loading */
 int at=-1;for(unsigned i=0;i<nfiles;i++)if(!strcmp(files[i].name,"test_170.wav"))at=(int)i;
 if(check(at>=0,"test_170.wav is in the samples folder"))return bad+1;
 selected=(unsigned)at;tap(SDL_CONTROLLER_BUTTON_BACK);
 bad+=check(near_to(bpm,170.0f)&&bank.bars==2u,"loading takes the sample's tempo");
 double seconds=loop_seconds();
 bad+=check(fabs(seconds-480.0/170.0)<0.02,"the engine loops two bars at 170");
 set_tempo(150.0f);playing=1;load_wav(files[at].path,0);playing=0;
 bad+=check(near_to(bpm,150.0f),"loading while playing keeps the tempo");
 save_state();set_tempo(90.0f);load_state();
 bad+=check(near_to(bpm,150.0f),"a session brings its own tempo back");
 /* the gamepad */
 controller_axis(SDL_CONTROLLER_AXIS_RIGHTY,-32000);tempo_stick(1000u);tempo_stick(1001u);tempo_stick(1400u);
 controller_axis(SDL_CONTROLLER_AXIS_RIGHTY,0);tempo_stick(1500u);
 bad+=check(near_to(bpm,152.0f),"the right stick turns the tempo");
 controller_axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT,32000);controller_axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT,0);
 bad+=check(playing,"R2 plays");tap(SDL_CONTROLLER_BUTTON_START);bad+=check(!playing,"START stops");
 show_screen(BOY_SCREEN_SEQUENCER);brk_step_t st;
 tap(SDL_CONTROLLER_BUTTON_Y);seq_read(seq_selected,&st);int up=st.pitch;
 controller_button(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,1);tap(SDL_CONTROLLER_BUTTON_Y);tap(SDL_CONTROLLER_BUTTON_Y);controller_button(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,0);
 seq_read(seq_selected,&st);bad+=check(up==1&&st.pitch==-1,"a step's pitch goes up and down");
 show_screen(BOY_SCREEN_PERFORMANCE);
 for(int order=0;order<2;order++){
  uint8_t a=order?SDL_CONTROLLER_BUTTON_BACK:SDL_CONTROLLER_BUTTON_START,b=order?SDL_CONTROLLER_BUTTON_START:SDL_CONTROLLER_BUTTON_BACK;
  loaded_sample[0]=0;
  controller_button(a,1);controller_button(b,1);controller_button(a,0);controller_button(b,0);
  bad+=check(quit_prompt&&running&&!playing&&!loaded_sample[0],"START + SELECT asks to quit and does nothing else");
  tap(SDL_CONTROLLER_BUTTON_B);bad+=check(!quit_prompt&&running,"B stays");
 }
 tap(SDL_CONTROLLER_BUTTON_START);bad+=check(playing,"START plays again after that");tap(SDL_CONTROLLER_BUTTON_START);
 tap(SDL_CONTROLLER_BUTTON_GUIDE);tap(SDL_CONTROLLER_BUTTON_A);bad+=check(!running,"A quits");
 return bad;
}

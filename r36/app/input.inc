/* SPDX-License-Identifier: MPL-2.0 */
/* Private input implementation fragment; included by native_main.c. */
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

/* SPDX-License-Identifier: MPL-2.0 */
/* Private gamepad implementation fragment; included by native_main.c. */
/* START and SELECT (SDL: Back) act when they are let go, so that the two together can ask to quit without also playing
 * or loading. R2 plays and stops at the press. */
static int start_held, select_held, start_select_used;
static void quit_ask(void){quit_prompt=1;}
static void tap_start(int down){
 start_held=down;
 if(down){if(select_held){start_select_used=1;quit_ask();}}
 else if(start_select_used){if(!select_held)start_select_used=0;}
 else action(SDLK_SPACE);
}
static void tap_select(int down){
 select_held=down;
 if(down){
  if(lower_pads){start_select_used=1;record_toggle();}
  else if(start_held){start_select_used=1;quit_ask();}
 }else if(start_select_used){if(!start_held)start_select_used=0;}
 else action(SDLK_RETURN);
}
static const int SLICE_OF_BUTTON[SDL_CONTROLLER_BUTTON_MAX]={
 [SDL_CONTROLLER_BUTTON_DPAD_LEFT]=1,[SDL_CONTROLLER_BUTTON_DPAD_UP]=2,[SDL_CONTROLLER_BUTTON_DPAD_RIGHT]=3,[SDL_CONTROLLER_BUTTON_DPAD_DOWN]=4,
 [SDL_CONTROLLER_BUTTON_Y]=5,[SDL_CONTROLLER_BUTTON_X]=6,[SDL_CONTROLLER_BUTTON_A]=7,[SDL_CONTROLLER_BUTTON_B]=8};
static int pad_of_button(uint8_t b){
 return b==SDL_CONTROLLER_BUTTON_A?0:b==SDL_CONTROLLER_BUTTON_B?1:b==SDL_CONTROLLER_BUTTON_X?2:b==SDL_CONTROLLER_BUTTON_Y?3:-1;
}
/* What each button plays is kept until it comes up, so a slice or pad can't hang when a layer or page changes
 * (held_slice, pad_held). */
static void fx_button(uint8_t b){
 switch(b){
  case SDL_CONTROLLER_BUTTON_DPAD_LEFT:fx_select(-1);break;
  case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:fx_select(1);break;
  case SDL_CONTROLLER_BUTTON_DPAD_UP:fx_mix(0.05f);break;
  case SDL_CONTROLLER_BUTTON_DPAD_DOWN:fx_mix(-0.05f);break;
  case SDL_CONTROLLER_BUTTON_Y:fx_wet(0.05f);break;
  case SDL_CONTROLLER_BUTTON_X:fx_wet(-0.05f);break;
  case SDL_CONTROLLER_BUTTON_A:fx_toggle();break;
  case SDL_CONTROLLER_BUTTON_B:fx_cycle_type();break;
 }
}
static void seq_button(uint8_t b){
 switch(b){
  case SDL_CONTROLLER_BUTTON_DPAD_LEFT:seq_select(-1);break;
  case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:seq_select(1);break;
  case SDL_CONTROLLER_BUTTON_DPAD_UP:seq_slice(1);break;
  case SDL_CONTROLLER_BUTTON_DPAD_DOWN:seq_slice(-1);break;
  case SDL_CONTROLLER_BUTTON_Y:seq_pitch(upper_slices?-1:1);break;
  case SDL_CONTROLLER_BUTTON_X:seq_probability();break;
  case SDL_CONTROLLER_BUTTON_A:seq_toggle();break;
  case SDL_CONTROLLER_BUTTON_B:seq_ratchet();break;
 }
}
static int slice_page_button(uint8_t b){
 switch(b){
  case SDL_CONTROLLER_BUTTON_DPAD_LEFT:slice_boundary_select(-1);return 1;
  case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:slice_boundary_select(1);return 1;
  case SDL_CONTROLLER_BUTTON_DPAD_UP:slice_boundary_move(1,upper_slices);return 1;
  case SDL_CONTROLLER_BUTTON_DPAD_DOWN:slice_boundary_move(-1,upper_slices);return 1;
 }
 return 0;
}
static void play_button(uint8_t b,int down){
 int pad=pad_of_button(b);
 if(!down){
  if(held_slice[b]){slice_action(held_slice[b]-1,0);held_slice[b]=0;}
  if(pad>=0&&pad_held[pad])fx_pad_action((unsigned)pad,0);
  return;
 }
 if(pad>=0&&lower_pads)fx_pad_action((unsigned)pad,1);
 else if(fx_page)fx_button(b);
 else if(seq_page)seq_button(b);
 else if(slice_page&&slice_page_button(b)){}
 else{held_slice[b]=SLICE_OF_BUTTON[b]+(upper_slices?8:0);slice_action(held_slice[b]-1,1);}
}
static void controller_button(uint8_t b,int down){
 if(b>=SDL_CONTROLLER_BUTTON_MAX)return;
 if(b==SDL_CONTROLLER_BUTTON_LEFTSHOULDER)lower_pads=down;
 else if(b==SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)upper_slices=down;
 if(quit_prompt&&down){
  if(b==SDL_CONTROLLER_BUTTON_A)running=0;
  else if(b==SDL_CONTROLLER_BUTTON_B)quit_prompt=0;
  return;
 }
 if(SLICE_OF_BUTTON[b]){play_button(b,down);return;}
 switch(b){
  case SDL_CONTROLLER_BUTTON_START:tap_start(down);break;
  case SDL_CONTROLLER_BUTTON_BACK:tap_select(down);break;
  case SDL_CONTROLLER_BUTTON_GUIDE:if(down)quit_ask();break;
  case SDL_CONTROLLER_BUTTON_LEFTSTICK:
   if(!down)break;
   if(slice_page)show_screen(BOY_SCREEN_PERFORMANCE);
   else if(upper_slices)show_screen(BOY_SCREEN_SLICE_EDITOR);
   else show_screen(active_screen==BOY_SCREEN_FX_CHAIN?BOY_SCREEN_PERFORMANCE:BOY_SCREEN_FX_CHAIN);
   break;
  case SDL_CONTROLLER_BUTTON_RIGHTSTICK:
   if(down)show_screen(active_screen==BOY_SCREEN_SEQUENCER?BOY_SCREEN_PERFORMANCE:BOY_SCREEN_SEQUENCER);
   break;
 }
}
/* -1 or 1 when a stick passes its threshold, 0 otherwise; keeps the axis' last value */
#define STICK_ON 16000
static int stick_step(int *last,int value){
 int step=value>STICK_ON&&*last<=STICK_ON?1:value< -STICK_ON&&*last>= -STICK_ON?-1:0;
 *last=value;return step;
}
static void controller_axis(uint8_t axis,int value){
 int step;
 switch(axis){
  case SDL_CONTROLLER_AXIS_LEFTX:
   step=stick_step(&axis_x,value);if(!step||quit_prompt)break;
   if(fx_page)fx_select(step);else if(seq_page)seq_select(step);else browse(step);
   break;
  case SDL_CONTROLLER_AXIS_LEFTY:
   step=stick_step(&axis_y,value);if(!step||quit_prompt)break;
   if(fx_page)fx_mix(-0.05f*(float)step);else if(seq_page)seq_slice(-step);else browse(step);
   break;
  case SDL_CONTROLLER_AXIS_RIGHTX:axis_rx=value;break;
  case SDL_CONTROLLER_AXIS_RIGHTY:axis_ry=value;break;
  case SDL_CONTROLLER_AXIS_TRIGGERRIGHT:if(stick_step(&trigger_r,value)>0&&!quit_prompt)action(SDLK_SPACE);break;
 }
}
static void controller_event(const SDL_Event *e){
 if(e->type==SDL_CONTROLLERBUTTONDOWN||e->type==SDL_CONTROLLERBUTTONUP)controller_button(e->cbutton.button,e->type==SDL_CONTROLLERBUTTONDOWN);
 else if(e->type==SDL_CONTROLLERAXISMOTION)controller_axis(e->caxis.axis,e->caxis.value);
}
/* The right stick is the tempo on every page: up / down a whole BPM, left / right a tenth; held, it goes on. */
static void tempo_stick(uint32_t now){
 static uint32_t next;static int was;
 float step=axis_ry< -STICK_ON?1.0f:axis_ry>STICK_ON?-1.0f:axis_rx>STICK_ON?0.1f:axis_rx< -STICK_ON?-0.1f:0.0f;
 if(step==0.0f||quit_prompt){was=0;return;}
 if(was&&(int32_t)(now-next)<0)return;
 next=now+(was?90u:350u);was=1;
 nudge_tempo(step);snprintf(status,sizeof status,"Tempo %.1f",bpm);
}

/* SPDX-License-Identifier: MPL-2.0 */
/* Private ui render implementation fragment; included by native_main.c. */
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

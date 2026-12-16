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
  else if(ch=='='){special[1]=7;special[3]=7;}else if(ch==','){special[3]=2;special[4]=4;}else if(ch=='\''){special[0]=2;special[1]=2;}
  else if(ch=='('){special[0]=1;special[1]=2;special[2]=2;special[3]=2;special[4]=1;}else if(ch==')'){special[0]=4;special[1]=2;special[2]=2;special[3]=2;special[4]=4;}
  else if(ch=='_'){special[4]=7;}else if(ch=='+'){special[1]=2;special[2]=7;special[3]=2;}
  if(ch!=' ')for(int row=0;row<5;row++)for(int col=0;col<3;col++)if(rows[row]&(1u<<(2-col))){SDL_Rect q={x+col*scale,y+row*scale,scale,scale};SDL_RenderFillRect(ren,&q);}
  x+=4*scale;
 }
}
static void fill_rect(int x,int y,int w,int h,Uint8 r,Uint8 g,Uint8 b){
 SDL_SetRenderDrawColor(ren,r,g,b,255);SDL_Rect q={x,y,w,h};SDL_RenderFillRect(ren,&q);
}
/* The sizes every screen is built from. The text grows with the shorter room, the bars with the height, so a wide or a
 * small screen keeps its blocks tall enough for what is written in them. */
typedef struct { int scale,head,foot,title,value; } layout_t;
static layout_t layout_for(int w,int h){
 layout_t l;int by_w=w/360,by_h=h/360;
 l.scale=by_w<by_h?by_w:by_h;if(l.scale<1)l.scale=1;if(l.scale>3)l.scale=3;
 l.head=h/9;if(l.head>60*l.scale)l.head=60*l.scale;if(l.head<24)l.head=24;
 l.foot=h/10;if(l.foot>48*l.scale)l.foot=48*l.scale;if(l.foot<20)l.foot=20;
 l.title=w<400?2*l.scale:3*l.scale;l.value=w<400?l.scale:2*l.scale;
 return l;
}
static int text_w(const char *text,int scale){int n=(int)strlen(text);return n?(4*n-1)*scale:0;}
/* text cut off at the width it has */
static void draw_text_fit(int x,int y,int width,const char *text,int scale,Uint8 r,Uint8 g,Uint8 b){
 char t[128];int room=(width+scale)/(4*scale);if(room<1)return;
 if(room>(int)sizeof t-1)room=(int)sizeof t-1;
 snprintf(t,sizeof t,"%.*s",room,text);draw_text(x,y,t,scale,r,g,b);
}
static void draw_head(int w,const layout_t *l,const char *title,const char *value){
 int m=w/36;
 fill_rect(0,0,w,l->head,42,34,30);fill_rect(m,l->head/4,w/80+1,l->head/2,230,164,70);
 draw_text(m+w/40+4,(l->head-5*l->title)/2,title,l->title,244,222,190);
 draw_text(w-m-text_w(value,l->value),(l->head-5*l->value)/2,value,l->value,230,164,70);
 if(record_fp){int rw=text_w("REC",l->value)+8*l->scale,rx=w-2*m-text_w(value,l->value)-rw;
  fill_rect(rx,l->head/2-5*l->value,rw,10*l->value,126,42,30);draw_text(rx+4*l->scale,(l->head-5*l->value)/2,"REC",l->value,255,220,190);}
}
/* up to two lines; the gamepad's words when one is there, as on every handheld, else the keyboard's */
static void draw_foot(int w,int h,const layout_t *l,const char *a,const char *b){
 int m=w/36,s=l->scale,y=h-l->foot;
 if(w>=600&&text_w(a,2*s)<=w-2*m&&text_w(b,2*s)<=w-2*m&&l->foot>=28*s)s*=2;
 fill_rect(0,y,w,l->foot,42,34,30);
 if(b[0]){draw_text_fit(m,y+(l->foot/2-5*s)/2+s,w-2*m,a,s,236,207,164);draw_text_fit(m,y+l->foot/2+(l->foot/2-5*s)/2-s,w-2*m,b,s,185,165,138);}
 else draw_text_fit(m,y+(l->foot-5*s)/2,w-2*m,a,s,236,207,164);
}
static int use_pad_words(void){return controller||getenv("CHOPPAH_HANDHELD")!=NULL;}
static void draw_quit_prompt(void){
 int w,h;SDL_GetRendererOutputSize(ren,&w,&h);layout_t l=layout_for(w,h);
 const char *q="QUIT CHOPPAH BOY",*n="THE SESSION IS SAVED",*k=use_pad_words()?"A QUIT   B STAY":"ENTER QUIT   ESC STAY";
 int bw=w*3/4,bh=h/3,x=(w-bw)/2,y=(h-bh)/2,s=l.value;
 fill_rect(x-2*l.scale,y-2*l.scale,bw+4*l.scale,bh+4*l.scale,230,164,70);fill_rect(x,y,bw,bh,22,19,18);
 draw_text((w-text_w(q,s))/2,y+bh/5,q,s,244,222,190);
 draw_text((w-text_w(n,l.scale))/2,y+bh/2-3*l.scale,n,l.scale,185,165,138);
 draw_text((w-text_w(k,s))/2,y+bh*3/4-3*s,k,s,230,164,70);
}
static void present_frame(void){
 if(quit_prompt)draw_quit_prompt();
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
static void draw_slice_editor(int w,int h,const layout_t *l){
 int scale=l->scale,m=w/30,big=l->value;
 char line[96];snprintf(line,sizeof line,"CUT %02u",slice_selected+1u);draw_head(w,l,"SLICES",line);
 int x0=m,x1=w-m,y0=l->head+m,y1=h-l->foot-10*big;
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
  draw_text(m,y1+(h-l->foot-y1-5*big)/2,line,big,236,207,164);
 }else draw_text(x0+m,y0+m,"LOAD A WAV FIRST",big,230,164,70);
 if(use_pad_words())draw_foot(w,h,l,"LEFT RIGHT CUT   UP DOWN MOVE","R1 FINE   L3 BACK");
 else draw_foot(w,h,l,"LEFT RIGHT CUT   UP DOWN MOVE","PGUP PGDN FINE   C BACK");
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
 SDL_GetRendererOutputSize(ren,&w,&h);layout_t l=layout_for(w,h);int scale=l.scale,m=w/36;
 SDL_SetRenderDrawColor(ren,22,19,18,255);SDL_RenderClear(ren);
 if(slice_page){draw_slice_editor(w,h,&l);return;}
 if(fx_page){
  snprintf(line,sizeof line,"WET %d",(int)(fx_settings.wet*100.0f+0.5f));draw_head(w,&l,"FX CHAIN",line);
  int gap=w/60,cw=(w-2*m-2*gap)/3,top=l.head+gap,ch=(h-l.foot-top-2*gap)/2;
  /* four lines and the meter share the card's height */
  int ts=2*l.scale,row=(ch-3*l.scale)/5;while(ts>1&&(5*ts>row-ts||text_w("TREMOLO",ts)>cw-8*l.scale))ts--;
  int pad=cw/14;
  for(unsigned i=0;i<BRK_FX_SLOTS;i++){
   brk_fxslot_t *slot=fx_slot(i);int x=m+(int)(i%3)*(cw+gap),y=top+(int)(i/3)*(ch+gap),ty=y+(row-5*ts)/2+2*l.scale;
   int sel=i==fx_selected,empty=slot->type==FXT_EMPTY;
   fill_rect(x,y,cw,ch,sel?91:42,sel?55:36,sel?38:32);
   snprintf(line,sizeof line,"SLOT %u",i+1);draw_text(x+pad,ty,line,ts,191,151,108);
   draw_text_fit(x+pad,ty+row,cw-2*pad,BRK_FXT_NAME[slot->type],ts,empty?150:244,empty?145:222,empty?135:190);
   if(empty)continue;
   draw_text(x+pad,ty+2*row,slot->on?"ON":"BYPASS",ts,slot->on?230:150,slot->on?164:145,slot->on?70:135);
   snprintf(line,sizeof line,"MIX %u",(unsigned)(slot->mix*100.0f+0.5f));draw_text(x+pad,ty+3*row,line,ts,185,170,145);
   if(sel){int by=y+4*row+row/2,bh=2*l.scale;float level=meter.out;if(level<0)level=0;if(level>1)level=1;
    fill_rect(x+pad,by,cw-2*pad,bh,60,50,44);fill_rect(x+pad,by,(int)((float)(cw-2*pad)*level),bh,230,164,70);}
  }
  if(use_pad_words())draw_foot(w,h,&l,"LEFT RIGHT SLOT   UP DOWN MIX   X Y WET","A ON OFF   B EFFECT   L3 BACK");
  else draw_foot(w,h,&l,"LEFT RIGHT SLOT   , . MIX   V W WET","T ON OFF   E EFFECT   F BACK");
  present_frame();return;
 }
 if(seq_page){
  snprintf(line,sizeof line,"%.1f BPM",bpm);draw_head(w,&l,"SEQUENCER",line);
  brk_step_t steps[BRK_STEPS_PER_BAR];SDL_LockMutex(lock);for(unsigned i=0;i<BRK_STEPS_PER_BAR;i++)brk_step_get_ctx(engine,i,&steps[i]);SDL_UnlockMutex(lock);
  /* two rows of eight, so that a step has room for its words */
  int gap=w/120+1,cw=(w-2*m-7*gap)/8,top=l.head+2*gap,ch=(h-l.foot-top-3*gap)/2;
  int row=ch/5,ts=2*l.scale;while(ts>1&&(5*ts>row-ts||text_w("P100",ts)>cw-4*l.scale))ts--;
  for(unsigned i=0;i<BRK_STEPS_PER_BAR;i++){
   int x=m+(int)(i%8u)*(cw+gap),y=top+(int)(i/8u)*(ch+gap),active=playing&&(int)i==state.bar16,pad=(cw-text_w("P100",ts))/2,ty=y+(row-5*ts)/2;
   brk_step_t *st=&steps[i];
   fill_rect(x,y,cw,ch,active?190:(st->on?75:38),active?112:(st->on?70:35),active?54:(st->on?60:34));
   snprintf(line,sizeof line,"%02u",i+1);draw_text(x+pad,ty,line,ts,active?255:190,active?225:151,active?170:108);
   if(st->slice<0)snprintf(line,sizeof line,"LOOP");else snprintf(line,sizeof line,"S%02d",(int)st->slice+1);
   draw_text(x+pad,ty+row,line,ts,st->on?245:125,st->on?215:125,st->on?170:125);
   snprintf(line,sizeof line,"R%u",st->ratchet);draw_text(x+pad,ty+2*row,line,ts,st->on?210:115,st->on?180:115,st->on?145:115);
   snprintf(line,sizeof line,"P%u",st->prob);draw_text(x+pad,ty+3*row,line,ts,st->on?210:115,st->on?180:115,st->on?145:115);
   snprintf(line,sizeof line,"%+d",st->pitch);draw_text(x+pad,ty+4*row,line,ts,st->on?210:115,st->on?180:115,st->on?145:115);
   if(i==seq_selected)for(int k=0;k<2*l.scale;k++){SDL_Rect q={x+k,y+k,cw-2*k,ch-2*k};SDL_SetRenderDrawColor(ren,230,164,70,255);SDL_RenderDrawRect(ren,&q);}
  }
  if(use_pad_words())draw_foot(w,h,&l,"LEFT RIGHT STEP   UP DOWN SLICE   A ON OFF","B REPEATS   X CHANCE   Y PITCH UP   R1 Y DOWN");
  else draw_foot(w,h,&l,"ARROWS STEP AND SLICE   ENTER ON OFF","R REPEATS   P CHANCE   Z X PITCH   S BACK");
  present_frame();return;
 }
 snprintf(line,sizeof line,"%.1f BPM",bpm);draw_head(w,&l,"CHOPPAH BOY",line);
 int lab=l.value,gap=w/90+1,top=l.head+gap+5*lab+gap,bottom=h-l.foot-gap;
 int list_w=w*35/100,pad=3*scale,rs=scale;
 if(w>=600&&(h-l.foot-l.head)/(9*2*scale)>=8)rs=w>=1000?2*scale:scale+(scale<2);
 draw_text(m,l.head+gap,"SAMPLES",lab,191,151,108);
 fill_rect(m,top,list_w,bottom-top,32,28,26);
 int row_h=9*rs,visible=(bottom-top-2*pad)/row_h;if(visible<1)visible=1;
 unsigned first=selected>=(unsigned)visible?selected-(unsigned)visible+1u:0u;
 for(int row=0;row<visible&&first+(unsigned)row<nfiles;row++){
  unsigned ix=first+(unsigned)row;int y=top+pad+row*row_h;
  if(ix==selected)fill_rect(m+scale,y,list_w-2*scale,row_h,88,54,39);
  draw_text_fit(m+pad,y+2*rs,list_w-2*pad,files[ix].name,rs,ix==selected?255:180,ix==selected?210:178,ix==selected?142:166);
 }
 if(!nfiles){draw_text_fit(m+pad,top+2*pad,list_w-2*pad,"NO WAV FILES",rs,230,164,70);draw_text_fit(m+pad,top+2*pad+row_h,list_w-2*pad,"PUT THEM IN",rs,185,165,138);draw_text_fit(m+pad,top+2*pad+2*row_h,list_w-2*pad,"SAMPLES",rs,185,165,138);}
 int grid_x=m+list_w+2*gap,grid_w=w-m-grid_x,bar=2*scale,grid_h=bottom-top-bar-gap;
 int cw=(grid_w-3*gap)/4,ch=(grid_h-3*gap)/4,ns=3*scale;while(ns>1&&(5*ns>ch-2*ns||text_w("16",ns)>cw-2*ns))ns--;
 draw_text(grid_x,l.head+gap,"SLICES",lab,191,151,108);
 for(int i=0;i<16;i++){
  int x=grid_x+(i%4)*(cw+gap),y=top+(i/4)*(ch+gap);
  int active=playing&&state.slice==i;for(unsigned b=0;b<SDL_CONTROLLER_BUTTON_MAX;b++)if(held_slice[b]==i+1)active=1;
  fill_rect(x,y,cw,ch,active?190:67,active?112:73,active?54:68);
  snprintf(line,sizeof line,"%02d",i+1);draw_text(x+(cw-text_w(line,ns))/2,y+(ch-5*ns)/2,line,ns,active?255:210,active?226:194,active?170:154);
 }
 if(bank.pcm&&bank.len){
  float p=state.pos/(float)bank.len;if(p<0)p=0;if(p>1)p=1;
  fill_rect(grid_x,bottom-bar,grid_w,bar,62,52,46);
  fill_rect(grid_x,bottom-bar,(int)((float)grid_w*p),bar,230,164,70);
 }
 if(use_pad_words())draw_foot(w,h,&l,status,"R2 PLAY   SELECT LOAD   R STICK TEMPO   L3 FX   R3 SEQ");
 else draw_foot(w,h,&l,status,"SPACE PLAY   ENTER LOAD   - = TEMPO   F FX   S SEQ   C SLICES");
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

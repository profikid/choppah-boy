/* SPDX-License-Identifier: MPL-2.0 */
/* Private sequencer implementation fragment; included by native_main.c. */
static void seq_read(unsigned i,brk_step_t *step){SDL_LockMutex(lock);brk_step_get_ctx(engine,i,step);SDL_UnlockMutex(lock);}
static void seq_write(unsigned i,const brk_step_t *step){SDL_LockMutex(lock);brk_step_set_ctx(engine,i,step);SDL_UnlockMutex(lock);}
static void seq_select(int direction){seq_selected=(seq_selected+BRK_STEPS_PER_BAR+(direction>0?1:BRK_STEPS_PER_BAR-1))%BRK_STEPS_PER_BAR;}
static void seq_toggle(void){brk_step_t st;seq_read(seq_selected,&st);st.on=(uint8_t)!st.on;if(st.on){if(!st.ratchet)st.ratchet=1;if(!st.prob)st.prob=100;}seq_write(seq_selected,&st);}
static void seq_slice(int direction){brk_step_t st;seq_read(seq_selected,&st);int slice=st.slice;if(slice<0)slice=direction>0?0:15;else slice=(slice+16+(direction>0?1:15))%16;st.slice=(int8_t)slice;st.on=1;if(!st.ratchet)st.ratchet=1;if(!st.prob)st.prob=100;seq_write(seq_selected,&st);}
static void seq_set_slice(unsigned slice){brk_step_t st;seq_read(seq_selected,&st);st.slice=(int8_t)(slice%16u);st.on=1;if(!st.ratchet)st.ratchet=1;if(!st.prob)st.prob=100;seq_write(seq_selected,&st);}
static void seq_ratchet(void){brk_step_t st;seq_read(seq_selected,&st);st.ratchet=(uint8_t)(st.ratchet>=4u?1u:st.ratchet+1u);seq_write(seq_selected,&st);}
static void seq_probability(void){static const uint8_t p[]={100,75,50,25,0};brk_step_t st;seq_read(seq_selected,&st);unsigned i=0;while(i<4u&&st.prob!=p[i])i++;st.prob=p[(i+1u)%5u];seq_write(seq_selected,&st);}
static void seq_pitch(int direction){brk_step_t st;seq_read(seq_selected,&st);int pitch=st.pitch+direction;if(pitch< -12)pitch=-12;if(pitch>12)pitch=12;st.pitch=(int8_t)pitch;seq_write(seq_selected,&st);}
static void seq_init(void){SDL_LockMutex(lock);for(unsigned i=0;i<BRK_STEPS_PER_BAR;i++){brk_step_t st;brk_step_get_ctx(engine,i,&st);if(!st.ratchet)st.ratchet=1;if(!st.prob)st.prob=100;brk_step_set_ctx(engine,i,&st);}SDL_UnlockMutex(lock);}

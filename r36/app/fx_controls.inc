/* SPDX-License-Identifier: MPL-2.0 */
/* Private fx controls implementation fragment; included by native_main.c. */
static void fx_select(int direction){fx_selected=(fx_selected+BRK_FX_SLOTS+(direction>0?1:BRK_FX_SLOTS-1))%BRK_FX_SLOTS;fx_commit();}
static void fx_cycle_type(void){
 brk_fxslot_t *slot=fx_slot(fx_selected);unsigned type=slot->type;
 do{type++;if(type>=BRK_NFXT)type=FXT_EMPTY;}while(type==FXT_TAPE);
 brk_fx_slot_defaults(slot,(int)type);slot->on=type!=FXT_EMPTY;
 brk_fxx_defaults(&fx_more[fx_selected],(int)type);brk_mbc_defaults(&fx_mbc[fx_selected]);fx_commit();
}
static void fx_toggle(void){
 brk_fxslot_t *slot=fx_slot(fx_selected);
 if(slot->type==FXT_EMPTY){brk_fx_slot_defaults(slot,FXT_FILTER);slot->on=1u;brk_fxx_defaults(&fx_more[fx_selected],FXT_FILTER);}
 else slot->on=(uint8_t)!slot->on;
 fx_commit();
}
static void fx_mix(float delta){brk_fxslot_t *slot=fx_slot(fx_selected);slot->mix+=delta;if(slot->mix<0)slot->mix=0;if(slot->mix>1)slot->mix=1;fx_commit();}
static void fx_wet(float delta){fx_settings.wet+=delta;if(fx_settings.wet<0)fx_settings.wet=0;if(fx_settings.wet>1)fx_settings.wet=1;fx_commit();}
static void fx_pad_action(unsigned pad,int down){if(pad>=BRK_PAD_V)return;pad_held[pad]=(uint8_t)down;SDL_LockMutex(lock);brk_fx_set_pad_ctx(fx,pad,&fx_pads[pad],(uint32_t)down);SDL_UnlockMutex(lock);}
static void slice_action(int slice,int down){SDL_LockMutex(lock);brk_key_ctx(engine,slice,down);SDL_UnlockMutex(lock);}
static void set_tempo(float value){
 if(value<60.0f)value=60.0f;
 if(value>200.0f)value=200.0f;
 bpm=value;
 SDL_LockMutex(lock);brk_tempo_ctx(engine,bpm);brk_fx_tempo_ctx(fx,bpm);SDL_UnlockMutex(lock);
}
static void nudge_tempo(float delta){set_tempo(roundf((bpm+delta)*10.0f)/10.0f);}

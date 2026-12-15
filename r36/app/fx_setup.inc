/* SPDX-License-Identifier: MPL-2.0 */
/* Private fx setup implementation fragment; included by native_main.c. */
static brk_fxslot_t *fx_slot(unsigned slot){return slot<BRK_FX_SAVED?&fx_settings.slot[slot]:&fx_ext[slot-BRK_FX_SAVED];}
static void fx_commit(void){
 SDL_LockMutex(lock);
 brk_fx_set_ctx(fx,&fx_settings);
 for(unsigned i=BRK_FX_SAVED;i<BRK_FX_SLOTS;i++)brk_fx_set_ext_ctx(fx,i,&fx_ext[i-BRK_FX_SAVED]);
 for(unsigned i=0;i<BRK_FX_SLOTS;i++){
  fx_more[i].type=fx_slot(i)->type;brk_fx_set_fxx_ctx(fx,i,&fx_more[i]);
  if(fx_slot(i)->type==FXT_MBCOMP)brk_fx_set_mbc_ctx(fx,i,&fx_mbc[i]);
 }
 brk_fx_watch_ctx(fx,fx_selected);
 SDL_UnlockMutex(lock);
}
static void fx_init(void){
 brk_fx_defaults(&fx_settings);
 brk_fx_slot_defaults(&fx_settings.slot[0],FXT_FILTER);fx_settings.slot[0].on=1u;
 brk_fx_slot_defaults(&fx_settings.slot[1],FXT_DRIVE);fx_settings.slot[1].on=1u;
 brk_fx_slot_defaults(&fx_settings.slot[2],FXT_REVERB);fx_settings.slot[2].on=1u;fx_settings.slot[2].mix=0.22f;
 brk_fx_slot_defaults(&fx_settings.slot[3],FXT_EMPTY);
 for(unsigned i=0;i<2;i++)brk_fx_slot_defaults(&fx_ext[i],FXT_EMPTY);
 for(unsigned i=0;i<BRK_FX_SLOTS;i++){brk_fxx_defaults(&fx_more[i],fx_slot(i)->type);brk_mbc_defaults(&fx_mbc[i]);}
 static const uint8_t pad_types[BRK_PAD_V]={FXT_FILTER,FXT_CRUNCH,FXT_REVERB,FXT_DELAY};
 for(unsigned i=0;i<BRK_PAD_V;i++){brk_fx_slot_defaults(&fx_pads[i],pad_types[i]);fx_pads[i].on=1u;}
 brk_dub_params_t dub;brk_fx_dub_preset(0u,&dub);
 SDL_LockMutex(lock);
 brk_fx_pad_buffer_ctx(fx,fx_pool_mem);
 brk_fx_delay_buffer_ctx(fx,dub_mem,65536u);
 brk_fx_set_dub_ctx(fx,BRK_DUB_CHAIN,&dub);brk_fx_set_dub_ctx(fx,BRK_DUB_PAD,&dub);
 brk_fx_set_ctx(fx,&fx_settings);
 for(unsigned i=BRK_FX_SAVED;i<BRK_FX_SLOTS;i++)brk_fx_set_ext_ctx(fx,i,&fx_ext[i-BRK_FX_SAVED]);
 for(unsigned i=0;i<BRK_FX_SLOTS;i++)brk_fx_set_fxx_ctx(fx,i,&fx_more[i]);
 for(unsigned i=0;i<BRK_PAD_V;i++)brk_fx_set_pad_ctx(fx,i,&fx_pads[i],0u);
 brk_fx_tempo_ctx(fx,bpm);brk_fx_watch_ctx(fx,fx_selected);
 SDL_UnlockMutex(lock);
}

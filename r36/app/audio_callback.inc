/* SPDX-License-Identifier: MPL-2.0 */
/* Private audio callback implementation fragment; included by native_main.c. */
static void audio_cb(void*u,Uint8*stream,int bytes){
 (void)u;int16_t*out=(int16_t*)stream;unsigned frames=(unsigned)bytes/4,done=0;
 while(done<frames){unsigned n=frames-done;if(n>BLOCK)n=BLOCK;float mono[BLOCK],echo[BLOCK],verb[BLOCK],l[BLOCK],r[BLOCK];brk_status_t state;
  SDL_LockMutex(lock);brk_engine_context_render(engine,mono,n);brk_sends_ctx(engine,echo,verb);brk_status_ctx(engine,&state);brk_fx_process_ctx(fx,mono,NULL,echo,verb,NULL,l,r,n,state.pads);SDL_UnlockMutex(lock);
  for(unsigned i=0;i<n;i++){float a=l[i],b=r[i];if(a>1)a=1;if(a< -1)a=-1;if(b>1)b=1;if(b< -1)b=-1;out[(done+i)*2]=(int16_t)(a*32767);out[(done+i)*2+1]=(int16_t)(b*32767);}
  if(SDL_AtomicGet(&record_enabled)){
   uint32_t w=(uint32_t)SDL_AtomicGet(&record_write),ridx=(uint32_t)SDL_AtomicGet(&record_read);
   for(unsigned i=0;i<n;i++){
    uint32_t next=(w+1u)&REC_RING_MASK;
    if(next==ridx){SDL_AtomicSet(&record_overflow,1);SDL_AtomicSet(&record_enabled,0);break;}
    record_ring[w*2u]=out[(done+i)*2u];record_ring[w*2u+1u]=out[(done+i)*2u+1u];w=next;
   }
   SDL_AtomicSet(&record_write,(int)w);
  }
  done+=n;
 }
}

/* Local browser experiment: a compact doorway into native SONG/CHAIN.
 * No new note buffers. Part references use the existing project entry metadata.
 * Do not build or publish as a hardware release without format/budget work. */
static uint8_t chain_simple_saved[NTRK][4];
static void chain_simple_restore(void){
 chain_simple_mask=0;memset(chain_simple_saved,0,sizeof chain_simple_saved);memset(chain_simple_pick,0,sizeof chain_simple_pick);
 for(uint32_t k=0;k<NTRK;k++)if(lists.snd[k][0][0]==CHAIN_META){
  chain_simple_mask|=(uint8_t)(1u<<k);
  for(uint32_t j=0;j<4;j++)if(lists.snd[k][j][0]==CHAIN_META)chain_simple_saved[k][j]=lists.snd[k][j][1];
 }
 chain_simple_mode=chain_simple_mask!=0;ui.force=1;
}
static void chain_simple_links(uint32_t k) {
 for(uint32_t j=0;j<4;j++){
  lists.ent[k][j][1]=(uint8_t)(j<3&&lists.ent[k][j][0]&&lists.ent[k][j+1][0]?REPS_CHAIN:0);
  lists.snd[k][j][0]=CHAIN_META;lists.snd[k][j][1]=lists.ent[k][j][0]?0:chain_simple_saved[k][j];
 }
 bk.gen++;ui.force=1;
}
static void chain_simple_edit(void);
/* Local reservation: disabled parts keep their content during this session. */

static int chain_simple_reserve(uint32_t k,uint32_t j) {
 if(lists.ent[k][j][0])return 1;
 if(chain_simple_saved[k][j]&&pool_used(chain_simple_saved[k][j]-1u)){lists.ent[k][j][0]=chain_simple_saved[k][j];chain_simple_saved[k][j]=0;return 1;}
 if(j==0){
  if(trk_keep(k))return 0;
  if(trk_pid[k]){lists.ent[k][0][0]=trk_pid[k];return 1;}
 }
 uint32_t id=pool_alloc();
 if(id==NPAT)return 0;
 memset(bk_rec,0,BK_REC);rec_empty(bk_rec,&trk[k]);
 bk_rec[2]=(uint8_t)(64u+(poly_meter[k]?poly_steps(k,poly_meter[k],trk[k].p[P_SDIV]):64u));
 bk_rec[5]=(uint8_t)(motion_base_value(&trk[k],P_SGATE)+64);
 if(pat_keep_now(id,bk_rec))return 0;
 lists.ent[k][j][0]=(uint8_t)(id+1u);return 1;
}
/* Only the last active part may be shorter than 64 steps. Editing length
 * keeps all notes, including notes currently outside the playback loop. */
static uint32_t chain_part_len(uint32_t k,uint32_t j){
 uint32_t p=lists.ent[k][j][0];return !p?0u:trk_pid[k]==p?(uint32_t)trk[k].p[P_SLEN]:pool_len(p-1u);
}
static void chain_simple_knob(uint32_t slot,int32_t steps){
 uint32_t k=song.sel%NTRK,old;
 if(slot>3u||!steps)return;
 if(transport_busy()){ui_message("STOP FIRST");return;}
 old=chain_part_len(k,slot);
 if(!old&&slot){
  if(steps<0)return;
  for(uint32_t j=0;j<slot;j++)if(chain_part_len(k,j)!=64u){ui_message("PREV: 64 STEPS");return;}
 }
 int32_t len=clamp((int32_t)old+steps,slot?0:1,64);
 if(old&&(uint32_t)len==old)return;
 if(!((chain_simple_mask>>k)&1u)){
  for(uint32_t j=0;j<4;j++)if(lists.snd[k][j][0]||(j&&lists.ent[k][j][0])){ui_message("TRACK HAS SONG");return;}
 }
 if(trk_keep(k)){ui_message("SAVE FAILED");return;}
 chain_simple_mode=1;chain_simple_mask|=(uint8_t)(1u<<k);
 poly_meter[k]=0;poly_live_len[k]=0;poly_pending_len[k]=0;
 if(!old&&!chain_simple_reserve(k,slot)){ui_message("PATTERNS FULL");return;}
 uint32_t cut=len?slot+1u:slot;
 if(len<64&&cut<4u){
  if(lists.cur[k]>=cut&&(ent_go(k,cut-1u)&~2u)){ui_message("LOAD FAILED");return;}
  for(uint32_t j=cut;j<4;j++){if(lists.ent[k][j][0])chain_simple_saved[k][j]=lists.ent[k][j][0];lists.ent[k][j][0]=0;}
 }
 if(len){
  if(!chain_simple_unique(k,slot)){ui_message("PATTERNS FULL");return;}
  uint32_t previous=lists.cur[k]&3u;
  if(ent_go(k,slot)&~2u){ui_message("LOAD FAILED");return;}
  trk[k].p[P_SLEN]=(int16_t)len;motion_rebase(&trk[k]);
  if(trk_keep(k)){ui_message("SAVE FAILED");return;}
  if(previous!=slot&&lists.ent[k][previous][0]&&(ent_go(k,previous)&~2u)){ui_message("LOAD FAILED");return;}
  ui.cursor%=(uint32_t)trk[k].p[P_SLEN];
 }
 chain_simple_pick[k]=(uint8_t)slot;song_cancel_advance();chain_simple_links(k);ui.force=1;
}
/* Explicit edit entry only: SELECT, SEQ or OCT+. Part knobs stay on CHAIN. */
static void chain_simple_page(uint32_t graph){
 for(uint32_t i=0;i<NPAGES;i++)if(PAGES[i].fam==FAM_SEQ&&PAGES[i].graph==graph){
  ui.page=(uint8_t)i;ui.fam_last[FAM_SEQ]=ui.page;page_entered();ui.force=1;return;
 }
}
static uint32_t chain_simple_count(uint32_t k){
 uint32_t n=0;while(n<4&&lists.ent[k][n][0])n++;return n?n:1;
}
static int chain_simple_go(uint32_t k,uint32_t part){
 if(transport_busy()){ui_message("STOP FIRST");return 0;}
 if(ent_go(k,part)&~2u){ui_message("LOAD FAILED");return 0;}
 chain_simple_pick[k]=(uint8_t)part;sel_drop();return 1;
}
static void chain_simple_edit(void) {
 uint32_t k=song.sel%NTRK,p=chain_simple_pick[k]&3u;
 if(!lists.ent[k][p][0]){ui_message("PART IS OFF");return;}
 if(chain_simple_go(k,p)){chain_simple_page(GR_ROLL);ui.cursor=0;}
}
static int chain_simple_navigate(uint32_t graph,int32_t dir){
 uint32_t k=song.sel%NTRK;
 int own=(chain_simple_mask>>k)&1u;
 int32_t next;
 /* Browsing pages while playing must never load a part or stop at CHAIN.
  * NOTES follows the part actually playing; stopped navigation still visits A-D. */
 /* (fork) a track without parts: the pages in their order (NOTES first, CHAIN then PATTERN). SELECT past CHAIN made
  * part A of it (a song entry written into the project) and put NOTES after CHAIN from then on: 1-5, 1, 6-9, 2; playing,
  * past CHAIN came NOTES and then BAR, never PATTERN */
 if(!own)return 0;
 if(transport_busy()){
  if(graph==GR_CHAIN_SIMPLE&&dir>0){chain_simple_page(GR_ROLL);return 1;}
  if(own&&graph==GR_ROLL){chain_simple_page(dir>0?GR_STEPS:GR_CHAIN_SIMPLE);return 1;}
  if(own&&graph==GR_STEPS&&dir<0){chain_simple_page(GR_ROLL);return 1;}
  return 0;
 }
 if(graph==GR_CHAIN_SIMPLE&&dir>0){
  if(lists.ent[k][0][0]){chain_simple_pick[k]=0;chain_simple_edit();}
  else chain_simple_page(GR_ROLL);
  return 1;
 }
 if(graph==GR_STEPS&&dir<0)next=(int32_t)chain_simple_count(k)-1;
 else if(graph==GR_ROLL){
  next=(int32_t)(lists.cur[k]&3u)+dir;
  if(next<0||next>=(int32_t)chain_simple_count(k)){
   chain_simple_page(dir>0?GR_STEPS:GR_CHAIN_SIMPLE);return 1;
  }
 }else return 0;
 chain_simple_pick[k]=(uint8_t)next;chain_simple_edit();return 1;
}
static uint16_t chain_simple_color(uint32_t j) {
 static const uint16_t c[4]={RGB(245,192,105),RGB(80,220,199),RGB(204,157,244),RGB(118,185,255)};
 return c[j&3];
}
static void chain_simple_draw(void) {
 uint32_t k=song.sel%NTRK,part=lists.cur[k]&3u;
 char text[16]={'T',(char)('1'+k),0};
 cv_begin(240,64,T_BG);
 cv_text_in(0,4,240,&AF_M,"CHAIN / LIVE RECORD",T_THEME,T_BG);
 cv_text_in(0,30,240,&AF_M,text,T_TEXT,T_BG);cv_blit(0,0);
 cv_begin(240,128,T_BG);
 for(uint32_t j=0;j<4;j++){
  uint32_t p=lists.ent[k][j][0];int32_t y=(int32_t)j*30;
  uint16_t c=chain_simple_color(j),bg=chain_simple_pick[k]==j?T_SURF:T_BG;
  cv_rect(5,y,230,27,bg);cv_rect(5,y,3,27,c);
  text[0]=(char)('A'+j);text[1]=0;cv_text_in(10,y+7,24,&AF_S,text,c,bg);
  cv_text_in(40,y+7,42,&AF_S,p?"ON":"OFF",p?c:T_DIM,bg);
  if(p){fmt_int(text,(int32_t)(poly_live_len[k]?poly_live_len[k]:trk_pid[k]==p?trk[k].p[P_SLEN]:pool_len(p-1u)));cv_text_in(88,y+7,44,&AF_S,text,c,bg);cv_text_in(135,y+7,60,&AF_S,"STEPS",c,bg);}
  if(song.playing&&part==j&&((chain_simple_mask>>k)&1u))cv_rect(226,y+9,6,9,c);
 }cv_blit(0,64);
 cv_begin(240,48,T_BG);fmt_int(text,(int32_t)chain_summary_total(k));
 cv_text_in(30,0,74,&AF_S,text,T_THEME,T_BG);cv_text_in(105,0,105,&AF_S,"STEPS",T_THEME,T_BG);
 cv_text_in(0,16,240,&AF_S,"K1-K4: LENGTH | SELECT: EDIT",T_TEXT,T_BG);
 cv_text_in(0,33,240,&AF_S,(song.rec&(1u<<k))?"REC ON":"REC: START RECORDING",T_DIM,T_BG);
 cv_blit(0,192);ui.force=0;
}
/* Detach before destructive writes when a saved project or another entry owns the same notes. */
static int chain_simple_unique(uint32_t k,uint32_t j){
 uint32_t p=lists.ent[k][j][0]?lists.ent[k][j][0]:chain_simple_saved[k][j];
 if(!p||p>NPAT)return 1;
 if(!pat_refs(p-1u,k,j))return 1;
 uint32_t id=pool_alloc();if(id==NPAT||pat_read(p-1u,bk_rec)||pat_keep_now(id,bk_rec))return 0;
 if(lists.ent[k][j][0])lists.ent[k][j][0]=(uint8_t)(id+1u);
 else {chain_simple_saved[k][j]=(uint8_t)(id+1u);lists.snd[k][j][1]=(uint8_t)(id+1u);}
 if(lists.cur[k]==j&&trk_pid[k]==p)trk_pid[k]=(uint8_t)(id+1u);
 return 1;
}
static void chain_simple_clear_parts(void) {
 uint32_t k=song.sel%NTRK;
 if(transport_busy()){ui_message("STOP FIRST");return;}
 if(trk_keep(k)){ui_message("SAVE FAILED");return;}
 for(uint32_t j=0;j<4;j++){
  if(!chain_simple_unique(k,j)){ui_message("PATTERNS FULL");return;}
  uint32_t p=lists.ent[k][j][0]?lists.ent[k][j][0]:chain_simple_saved[k][j];
  if(!p||p>NPAT)continue;
  if(pat_read(p-1u,bk_rec)){ui_message("LOAD FAILED");return;}
  uint8_t saved_time[5];memcpy(saved_time,bk_rec+2,5);
  rec_empty(bk_rec,0);memcpy(bk_rec+2,saved_time,5);
  if(pat_keep_now(p-1u,bk_rec)){ui_message("SAVE FAILED");return;}
 }
 for(uint32_t n=0;n<NSTEP;n++)step_clear(&trk[k].step[n]);
 motion_clear(&trk[k]);trk[k].nheld=0;trk[k].arp_phys=0;
 if(trk_pid[k]&&!pat_read(trk_pid[k]-1u,bk_rec))trk_sig[k]=proj_hash(bk_rec,BK_REC);
 bk.gen++;ui.force=1;ui_message("PARTS CLEARED");
}
static uint32_t chain_summary_total(uint32_t k){
 uint32_t total=0;for(uint32_t j=0;j<4;j++){uint32_t p=lists.ent[k][j][0];if(!p)break;total+=poly_live_len[k]?poly_live_len[k]:trk_pid[k]==p?(uint32_t)trk[k].p[P_SLEN]:pool_len(p-1u);}
 return total?total:(uint32_t)trk[k].p[P_SLEN];
}
/* Compact part strip: no bank reads, note summaries or extra buffers. */
static void chain_overview_draw(const track_t *t){
 uint32_t k=trk_index(t),cur=lists.cur[k]&3u;
 for(uint32_t j=0;j<4;j++){
  int32_t x=9+(int32_t)j*58;int active=lists.ent[k][j][0]!=0;
  uint16_t c=active?chain_simple_color(j):T_DIM;
  char label[2]={(char)('A'+j),0};
  cv_rect(x,26,42,32,ux_mix(T_BG,c,18));
  cv_text_in(x,33,42,&AF_M,label,c,ux_mix(T_BG,c,18));
  if(active&&j==cur){
   cv_line(x-2,24,x+44,24,T_TEXT);cv_line(x-2,60,x+44,60,T_TEXT);
   cv_line(x-2,24,x-2,60,T_TEXT);cv_line(x+44,24,x+44,60,T_TEXT);
  }
  if(j<3&&lists.ent[k][j+1][0])cv_text_in(x+43,34,15,&AF_S,">",T_DIM,T_BG);
 }
}
#ifdef __EMSCRIPTEN__
static void chain_simple_seed(void) {
 if(pool_used(0)){
  for(uint32_t k=0;k<NTRK;k++)if(lists.snd[k][0][0]!=CHAIN_META&&lists.ent[k][0][1]==REPS_CHAIN&&!lists.ent[k][4][0]){
   for(uint32_t j=0;j<4;j++)if(lists.snd[k][j][0])return;
   for(uint32_t j=0;j<4;j++)lists.snd[k][j][0]=CHAIN_META;
  }
  chain_simple_restore();return;
 }
 seq_stop();memset(lists.ent,0,sizeof lists.ent);memset(lists.snd,0,sizeof lists.snd);
 for(uint32_t k=0;k<2;k++){
  track_t *t=&trk[k];host_preset(t,0,k?2:1);t->p[P_SLEN]=64;t->p[P_SDIV]=2;t->p[P_LEVEL]=k?108:95;
  for(uint32_t part=0;part<(k?2u:4u);part++){
   memset(t->step,0,sizeof t->step);for(uint32_t j=0;j<NSTEP;j++)t->step[j].time=ST_REST;
   if(!k){static const uint8_t root[4]={50,46,53,48};uint8_t notes[4]={root[part],(uint8_t)(root[part]+3),(uint8_t)(root[part]+7),(uint8_t)(root[part]+12)};put_step(t,0,4,notes,ST_NOTE,0);for(uint32_t j=1;j<64;j++)t->step[j].time=ST_TIE;}
   else for(uint32_t j=0;j<64;j++)if((j&3u)!=0){uint8_t note=(uint8_t)(part?36:38);put_step(t,j,1,&note,ST_NOTE,0);}
   uint32_t id=k*4u+part;bk_pack(bk_rec,t);(void)pat_keep_now(id,bk_rec);lists.ent[k][part][0]=(uint8_t)(id+1u);
  }chain_simple_links(k);for(uint32_t j=0;j<NSTEP;j++)step_clear(&t->step[j]);motion_clear(t);trk_pid[k]=0;(void)ent_go(k,0);
 }
 host_preset(&trk[7],ENGI_DRUM,8);trk[7].p[P_SLEN]=16;trk[7].p[P_SDIV]=2;for(uint32_t j=0;j<64;j++){trk[7].step[j].n=0;trk[7].step[j].time=ST_REST;}for(uint32_t j=0;j<16;j+=4){uint8_t note=36;put_step(&trk[7],j,1,&note,ST_NOTE,0);}
 chain_simple_mode=1;chain_simple_mask=3;lists.song=SONG_OFF;sel_set(0);
 for(uint32_t i=0;i<NPAGES;i++)if(PAGES[i].graph==GR_CHAIN_SIMPLE){ui.page=(uint8_t)i;ui.fam_last[FAM_SEQ]=ui.page;ui.home=0;break;}ui.force=1;
}

#endif

// Build a flat, bounded benchmark set. Keep file boundaries for FTZ3 deduplication.
#include "fg.h"
static int fragment(Entry *e,FILE *out,uint32_t quota){
 FILE *f=OPEN(e->path,READ);
 if(!f)return 0;
 int ok=1;
 unsigned parts=e->size>quota?4:1;
 for(unsigned i=0;i<parts&&ok;i++){
  uint32_t left=parts==1?(uint32_t)e->size:quota/4;
  uint64_t at=parts==1?0:((e->size-left)/3)*i;
  if(SEEK(f,(int64_t)at,SEEK_SET))ok=0;
  while(left&&ok){
   uint32_t n=left>BLOCK_BYTES?BLOCK_BYTES:left;
   if(fread(plain,1,n,f)!=n||fwrite(plain,1,n,out)!=n)ok=0;
   left-=n;
  }
 }
 fclose(f);return ok;
}
static int make_sample(const PathCh *dst,const PathCh *meta,int count,PathCh **paths){
 items=calloc(MAX_ITEMS+1,sizeof(Entry));if(!items)return 0;
 for(int i=0;i<count;i++){
  if(!collect(joined(NULL,paths[i]),0,0)){release(0);return 0;}
 }
 uint32_t files=0;
 for(uint32_t i=1;i<=used;i++)if(!items[i].folder)files++;
 uint32_t take=files>FG_MAX_FILES?FG_MAX_FILES:files;
 if(!MKDIR(dst)){release(0);return 0;}
 PathCh *made[FG_MAX_FILES]={0};
 int ok=1;
 uint32_t idx=0,next=0;
 for(uint32_t i=1;i<=used&&next<take;i++){
  Entry *e=&items[i];if(e->folder)continue;
  uint32_t which=take==1?0:(uint32_t)(((uint64_t)next*(files-1))/(take-1));
  if(idx++!=which)continue;
  PathCh name[12];
#ifdef _WIN32
  swprintf(name,12,L"f%02u.bin",next);
#else
  snprintf(name,12,"f%02u.bin",next);
#endif
  PathCh *p=joined(dst,name);
  FILE *g=p?fresh(p,0):NULL;
  if(!g){free(p);ok=0;break;}
  made[next++]=p;
  uint32_t quota=original<=FG_LIMIT?FG_LIMIT:FG_LIMIT/take;
  ok=fragment(e,g,quota);
  if(fclose(g))ok=0;
  if(!ok)break;
 }
 if(ok){
  FILE *g=fresh(meta,0);
  if(!g)ok=0;
  else{
   ok=put32(g,(uint32_t)original)&&put32(g,(uint32_t)(original>>32))&&put32(g,next);
   if(fclose(g))ok=0;
   if(!ok)RM(meta);
  }
 }
 for(unsigned j=0;j<next;j++){
  if(!ok)RM(made[j]);
  free(made[j]);
 }
 if(!ok)RMDIR(dst);
 release(0);return ok;
}

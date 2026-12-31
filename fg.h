// F+G desktop policy. A result can participate only after a verified round trip.
#ifndef FT_FG_H
#define FT_FG_H
#define N 9
#define FG_DEFAULT 1
#define FG_MAX_FILES 64
#define FG_LIMIT (16u*1024u*1024u)
typedef unsigned long long U;
typedef struct{U size;double a,x,cpu,ram;int ok;} Row;

static inline int fg_winner(const Row *r){
 int best=-1;
 for(int i=0;i<N;i++){
  if(r[i].ok!=1)continue;
  if(best<0||r[i].size<r[best].size){best=i;continue;}
  if(r[i].size>r[best].size)continue;
  if((i>=5)!=(best>=5)){if(i>=5)best=i;continue;}
  if(r[i].a<r[best].a)best=i;
 }
 return best;
}
#endif

// Exercise the exact F+G selection function used by the desktop UI.
#include "fg.h"
#include <assert.h>
#include <stdio.h>
int main(int argc,char **argv){
 (void)argv;
 Row r[N]={0};
 assert(FG_DEFAULT==1);
 assert(fg_winner(r)==-1);
 r[0]=(Row){.size=123,.ok=1,.a=10};
 r[1]=(Row){.size=98,.ok=-1,.a=1};
 assert(fg_winner(r)==0);
 r[2]=(Row){.size=124,.ok=1,.a=5};
 assert(fg_winner(r)==0);
 r[6]=(Row){.size=123,.ok=1,.a=12};
 assert(fg_winner(r)==6);
 r[7]=(Row){.size=123,.ok=1,.a=3};
 assert(fg_winner(r)==7);
 r[4]=(Row){.size=122,.ok=1,.a=80};
 assert(fg_winner(r)==4);
 if(argc==1){puts("F+G default and ranking tests passed");return 0;}
 for(int i=0;i<N;i++)if(scanf("%llu %lf %d",&r[i].size,&r[i].a,&r[i].ok)!=3)return 1;
 printf("%d\n",fg_winner(r));return 0;
}

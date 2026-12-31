#include "header.h"
// FTZ2 single stream. 1 MiB blocks, LE32 lengths and CRC. No embedded paths.
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#define BLOCK_BYTES (1<<20)
static unsigned char plain[BLOCK_BYTES],delta[BLOCK_BYTES],one[BLOCK_BYTES+1],two[BLOCK_BYTES+1];
static uint32_t last[65536],tab[256];
static uint32_t crc(unsigned char*p,int n){
 uint32_t x=~0u;while(n--)x=tab[(x^*p++)&255]^(x>>8);return ~x;
}
static int put32(FILE*f,uint32_t v){
 for(int i=0;i<4;i++,v>>=8)if(putc(v&255,f)==EOF)return 0;
 return 1;
}
static int get32(FILE*f,uint32_t*v){
 *v=0;for(int i=0;i<4;i++){int c=getc(f);if(c<0)return 0;*v|=(uint32_t)c<<(8*i);}return 1;
}
// Literal runs 1..128, copies 4..131 with a 16-bit backward distance.
static int encode(unsigned char*s,int n,unsigned char*d){
 memset(last,0,sizeof last);int i=0,k=0,r=0;
 while(i<n){
  int m=0,j=0;
  if(i+4<=n){
   uint32_t v;memcpy(&v,s+i,4);unsigned h=(v*2654435761u)>>16;
   j=(int)last[h]-1;last[h]=i+1;
   if(j>=0&&i-j<=65535)while(m<131&&i+m<n&&s[j+m]==s[i+m])m++;
  }
  if(m>=4){
   if(k+3>=n)return n;
   d[k++]=128+m-4;d[k++]=(i-j)&255;d[k++]=(i-j)>>8;i+=m;r=0;
  }else{
   if(k+2>=n)return n;
   if(!r)d[k++]=0;
   d[k-r-1]=r;d[k++]=s[i++];r=(r+1)%128;
  }
 }
 return k;
}
static int decode(int k,int n){
 int i=0,o=0;while(i<k){
  int c=one[i++],len=c<128?c+1:c-128+4;
  if(o+len>n)return 0;
  if(c<128){if(i+len>k)return 0;memcpy(plain+o,one+i,len);o+=len;i+=len;}
  else{if(i+2>k)return 0;int back=one[i]+256*one[i+1];i+=2;
   if(!back||back>o)return 0;
   while(len--){plain[o]=plain[o-back];o++;}}
 }return o==n;
}
// Strategy controls encoding. The block tag defines the exact inverse.
static int permitted(int profile,int tag) {
 if(tag==0)return 1;
 switch(profile){
  case 0: return tag==1||tag==2;  // FTZ1
  case 'A': return tag>=1&&tag<=6;
  case 'B': return tag==1;
  case 'C': return tag==6;
  case 'D': return tag>=1&&tag<=6;
  default: return 0;
 }
}
static int choose_block(int profile,int n,int *tag) {
 *tag=0;
 if(profile!='B' && n>1){
  int j=1;
  while(j<n && plain[j]==plain[0])j++;
  if(j==n){one[0]=plain[0];*tag=6;return 1;}
 }
 if(profile=='C')return n;
 // Media: avoid spending five full passes on already compressed streams.
 if(profile=='D' && n>=65536){
  int promising=0;
  for(int j=0;j<3&&!promising;j++){
   int pos=(n-8192)*j/2;
   if(encode(plain+pos,8192,two)<8110)promising=1;
   for(int stride=1;stride<=8&&!promising;stride*=2){
    memcpy(delta,plain+pos,stride);
    for(int i=stride;i<8192;i++)delta[i]=plain[pos+i]-plain[pos+i-stride];
    if(encode(delta,8192,two)<8110)promising=1;
   }
  }
  if(!promising)return n;
 }
 int best=encode(plain,n,one);
 if(best<n)*tag=1;
 if(profile=='B')return best;
 for(int t=2;t<=5;t++){
  int stride=1<<(t-2);
  if(stride>=n)break;
  memcpy(delta,plain,stride);
  for(int i=stride;i<n;i++)delta[i]=plain[i]-plain[i-stride];
  int bytes=encode(delta,n,two);
  if(bytes<best){best=bytes;*tag=t;memcpy(one,two,bytes);}
 }
 return best;
}
static int pack(FILE*f,FILE*g,int profile){
#ifdef _WIN32
 if(_fseeki64(f,0,SEEK_END))return 0;
 int64_t end=_ftelli64(f);
 if(end<0||_fseeki64(f,0,SEEK_SET))return 0;
#else
 if(fseeko(f,0,SEEK_END))return 0;
 int64_t end=ftello(f);
 if(end<0||fseeko(f,0,SEEK_SET))return 0;
#endif
 if(!write_header(g,profile,(uint64_t)end,2))return 0;
 int n;uint32_t chain=0;
 while((n=fread(plain,1,BLOCK_BYTES,f))){
  if(end<n)return 0;
  end-=n;
  int tag,k=choose_block(profile,n,&tag);
  unsigned char*p=tag?one:plain;
  chain=chain*16777619u+crc(plain,n);
  if(!put32(g,n)||!put32(g,k)||!put32(g,chain)||putc(tag,g)<0||fwrite(p,1,k,g)!=(size_t)k)return 0;
 }
 return !end&&!ferror(f)&&put32(g,0)&&put32(g,chain);
}
static int restore_block(int tag,uint32_t k,uint32_t n){
  if(tag==0){if(k!=n)return 0;memcpy(plain,one,n);}
  else if(tag==6){if(k!=1)return 0;memset(plain,one[0],n);}
  else {
   if(!decode(k,n))return 0;
   if(tag>=2){
    unsigned stride=1u<<(tag-2);
    if(stride>=n)return 0;
    for(unsigned i=stride;i<n;i++)plain[i]+=plain[i-stride];
   }
  }
  return 1;
}
static int unpack(FILE*f,FILE*g){
 FtzHeader h;
 if(read_header(f,&h)<1||h.version>2)return 0;
 uint32_t n,k,sum,chain=0;
 while(get32(f,&n)){
  if(!n)return !h.size&&get32(f,&sum)&&sum==chain&&getc(f)==EOF&&!ferror(f);
  if(n>BLOCK_BYTES||!get32(f,&k)||!k||k>n||!get32(f,&sum))return 0;
  if(h.version==2){
   if(n>h.size || (n<BLOCK_BYTES && n!=h.size))return 0;
   h.size-=n;
  }
  int tag=getc(f);
  if(!permitted(h.profile,tag)||fread(one,1,k,f)!=k)return 0;
  if(!restore_block(tag,k,n))return 0;
  chain=chain*16777619u+crc(plain,n);
  if(chain!=sum||(g&&fwrite(plain,1,n,g)!=n))return 0;
 }return 0;
}
#include "archive.h"
#include "sample.h"
#ifdef _WIN32
int wmain(int argc,wchar_t**argv){
#else
int main(int argc,char**argv){
#endif
 if(argc<3||!argv[1][0]||argv[1][1])return 2;
 for(unsigned i=0;i<256;i++){uint32_t x=i;for(int j=0;j<8;j++)x=(x>>1)^((x&1)?0xedb88320u:0);tab[i]=x;}
 int op=argv[1][0];
 if(op=='s')return argc>=5&&make_sample(argv[2],argv[3],argc-4,argv+4)?0:8;
 if(op=='m'){
  if(argc<5||argv[3][0]<'A'||argv[3][0]>'D'||argv[3][1])return 2;
  return make_tree(argv[2],argv[3][0],argc-4,argv+4)?0:6;
 }
 if(!((op=='a'&&(argc==4||argc==5))||(op=='x'&&argc==4)||(op=='t'&&argc==3)))return 2;
 int profile=argc==5?argv[4][0]:'A';
 if(profile<'A'||profile>'D'||(argc==5&&argv[4][1]))return 2;
 FILE*f=OPEN(argv[2],READ);if(!f)return 3;
 if(op!='a'){
  FtzHeader h;
  int version=read_header(f,&h);
  if(version==3){
   int ok=read_tree(f,&h,op=='x'?argv[3]:NULL);
   fclose(f);return ok?0:7;
  }
  if(version<1||SEEK(f,0,SEEK_SET)){fclose(f);return 5;}
  if(op=='t'){int ok=unpack(f,NULL);fclose(f);return ok?0:5;}
 }
 FILE*g=fresh(argv[3],0);
 if(!g){fclose(f);return 4;}
 int ok=op=='a'?pack(f,g,profile):unpack(f,g);
 if(fclose(g)||ferror(f))ok=0;
 fclose(f);if(!ok)RM(argv[3]);return ok?0:5;
}

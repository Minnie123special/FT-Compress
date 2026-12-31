// FTZ1 single stream. 1 MiB blocks, LE32 lengths and CRC. No embedded paths.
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
static int pack(FILE*f,FILE*g){
 if(fwrite("FTZ1",1,4,g)!=4)return 0;
 int n;uint32_t chain=0;
 while((n=fread(plain,1,BLOCK_BYTES,f))){
  delta[0]=plain[0];for(int i=1;i<n;i++)delta[i]=plain[i]-plain[i-1];
  int a=encode(plain,n,one),b=encode(delta,n,two);
  int mode=b<a?2:a<n?1:0,k=b<a?b:a;
  unsigned char*p=mode==2?two:mode?one:plain;
  chain=chain*16777619u+crc(plain,n);
  if(!put32(g,n)||!put32(g,k)||!put32(g,chain)||putc(mode,g)<0||fwrite(p,1,k,g)!=(size_t)k)return 0;
 }return !ferror(f)&&put32(g,0)&&put32(g,chain);
}
static int unpack(FILE*f,FILE*g){
 uint32_t n,k,sum,chain=0;
 if(fread(one,1,4,f)!=4||memcmp(one,"FTZ1",4))return 0;
 while(get32(f,&n)){
  if(!n)return get32(f,&sum)&&sum==chain&&getc(f)==EOF&&!ferror(f);
  if(n>BLOCK_BYTES||!get32(f,&k)||!k||k>n||!get32(f,&sum))return 0;
  int mode=getc(f);if(mode<0||mode>2||fread(one,1,k,f)!=k)return 0;
  if(!mode){if(k!=n)return 0;memcpy(plain,one,n);}
  else if(!decode(k,n))return 0;
  if(mode==2)for(unsigned i=1;i<n;i++)plain[i]+=plain[i-1];
  chain=chain*16777619u+crc(plain,n);
  if(chain!=sum||fwrite(plain,1,n,g)!=n)return 0;
 }return 0;
}
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#define OPEN _wfopen
#define RM _wremove
#define READ L"rb"
int wmain(int argc,wchar_t**argv){
#else
#include <unistd.h>
#include <fcntl.h>
#define OPEN fopen
#define RM remove
#define READ "rb"
int main(int argc,char**argv){
#endif
 if(argc!=4||(argv[1][0]!='a'&&argv[1][0]!='x'))return 2;
 for(unsigned i=0;i<256;i++){uint32_t x=i;for(int j=0;j<8;j++)x=(x>>1)^((x&1)?0xedb88320u:0);tab[i]=x;}
 FILE*f=OPEN(argv[2],READ);if(!f)return 3;
#ifdef _WIN32
 int fd=_wopen(argv[3],_O_BINARY|_O_WRONLY|_O_CREAT|_O_EXCL,0600);
 FILE*g=fd<0?NULL:_fdopen(fd,"wb");
#else
 int fd=open(argv[3],O_WRONLY|O_CREAT|O_EXCL,0600);
 FILE*g=fd<0?NULL:fdopen(fd,"wb");
#endif
 if(!g){fclose(f);return 4;}
 int ok=argv[1][0]=='a'?pack(f,g):unpack(f,g);
 if(fclose(g)||ferror(f))ok=0;
 fclose(f);if(!ok)RM(argv[3]);return ok?0:5;
}

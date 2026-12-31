// FTZ3 directory stream. Included once after the FTZ block codec.
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#include <direct.h>
typedef wchar_t PathCh;
#define OPEN _wfopen
#define READ L"rb"
#define RM _wremove
#define MKDIR(p) (_wmkdir(p)==0)
#define RMDIR _wrmdir
#define SEP L'\\'
#define LEN wcslen
#define SAME(a,b) (!_wcsicmp(a,b))
#define SEEK _fseeki64
#define TELL _ftelli64
#define PATH_LIMIT 1024
#else
#include <unistd.h>
#include <dirent.h>
#include <strings.h>
typedef char PathCh;
#define OPEN fopen
#define READ "rb"
#define RM remove
#define MKDIR(p) (mkdir(p,0700)==0)
#define RMDIR rmdir
#define SEP '/'
#define LEN strlen
#define SAME(a,b) (!strcasecmp(a,b))
#define SEEK fseeko
#define TELL ftello
#define PATH_LIMIT 4096
#endif
#define MAX_ITEMS 100000u
#define MAX_NAME 1020
#define SLOTS 65536
typedef struct {
 PathCh *path;
 uint64_t size;
 uint32_t parent;
 int folder,created;
} Entry;
static Entry *items;
static uint32_t used;
static uint64_t original,duplicate;
static uint32_t manifest;
static unsigned char previous[BLOCK_BYTES];
static struct {int64_t offset; uint32_t len,check;} cache[SLOTS];

static FILE *fresh(const PathCh *p,int update){
#ifdef _WIN32
 int fd=_wopen(p,_O_BINARY|(update?_O_RDWR:_O_WRONLY)|_O_CREAT|_O_EXCL,0600);
 FILE*g=fd<0?NULL:_fdopen(fd,update?"w+b":"wb");
 if(fd>=0&&!g){_close(fd);RM(p);}
#else
 int fd=open(p,(update?O_RDWR:O_WRONLY)|O_CREAT|O_EXCL,0600);
 FILE*g=fd<0?NULL:fdopen(fd,update?"w+b":"wb");
 if(fd>=0&&!g){close(fd);RM(p);}
#endif
 return g;
}
static const PathCh* leaf(const PathCh *p){
 const PathCh *s=p;
 while(*p){if(*p==SEP
#ifdef _WIN32
 ||*p=='/'
#endif
 ){s=p+1;}
  p++;
 }
 return s;
}
static PathCh *joined(const PathCh *parent,const PathCh *name){
 size_t a=parent?LEN(parent):0,b=LEN(name);
 if(a+b+2>PATH_LIMIT)return NULL;
 PathCh *p=malloc((a+b+2)*sizeof *p);
 if(!p)return NULL;
 if(a){memcpy(p,parent,a*sizeof *p);p[a++]=SEP;}
 memcpy(p+a,name,(b+1)*sizeof *p);return p;
}
static int valid_name(const unsigned char *s,int n){
 if(n<=0||n>MAX_NAME||s[n-1]=='.'||s[n-1]==' ')return 0;
 int units=0;
 for(int i=0;i<n;){
  unsigned v=s[i++];
  if(v<32||v==127||(v<128&&strchr("\\/:*?\"<>|",v)))return 0;
  if(v>=128){
   int k=v<194?-1:v<224?1:v<240?2:v<=244?3:-1;
   if(k<0||i+k>n)return 0;
   v&=(1u<<(6-k))-1;
   for(int j=0;j<k;j++){
    if((s[i]&192)!=128)return 0;
    v=(v<<6)|(s[i++]&63);
   }
   if((k==2&&v<2048)||(k==3&&v<65536)||v>0x10ffff||(v>=0xd800&&v<=0xdfff))return 0;
  }
  units+=v>65535?2:1;
 }
 if(units>255)return 0;
 char stem[10]={0};int i=0;
 for(;i<n&&s[i]!='.'&&i<9;i++)stem[i]=s[i]>='a'&&s[i]<='z'?s[i]-32:s[i];
 while(i&&stem[i-1]==' ')stem[--i]=0;
 if(!strcmp(stem,"CON")||!strcmp(stem,"PRN")||!strcmp(stem,"AUX")||!strcmp(stem,"NUL")||
    !strcmp(stem,"CONIN$")||!strcmp(stem,"CONOUT$"))return 0;
 if((!strncmp(stem,"COM",3)||!strncmp(stem,"LPT",3))&&
    ((i==4&&stem[3]>='0'&&stem[3]<='9')||
     (i==5&&s[3]==194&&(s[4]==185||s[4]==178||s[4]==179))))return 0;
 return 1;
}
static int to_bytes(const PathCh *s,unsigned char *buf){
#ifdef _WIN32
 int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s,-1,(char*)buf,MAX_NAME+1,NULL,NULL)-1;
#else
 int n=(int)LEN(s);if(n>MAX_NAME)return 0;memcpy(buf,s,n+1);
#endif
 return valid_name(buf,n)?n:0;
}
static int from_bytes(unsigned char *s,int n,PathCh *out){
 if(!valid_name(s,n))return 0;
 s[n]=0;
#ifdef _WIN32
 return MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,(char*)s,-1,out,MAX_NAME+1)>0;
#else
 memcpy(out,s,n+1);return 1;
#endif
}
static int describe(const PathCh *p,int *folder,uint64_t *size){
#ifdef _WIN32
 WIN32_FILE_ATTRIBUTE_DATA d;
 if(!GetFileAttributesExW(p,GetFileExInfoStandard,&d)||
    (d.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DEVICE)))return 0;
 *folder=!!(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY);
 *size=*folder?0:((uint64_t)d.nFileSizeHigh<<32)|d.nFileSizeLow;
#else
 struct stat st;
 if(lstat(p,&st)||(!S_ISREG(st.st_mode)&&!S_ISDIR(st.st_mode)))return 0;
 *folder=S_ISDIR(st.st_mode);*size=*folder?0:(uint64_t)st.st_size;
#endif
 return 1;
}
static int collect(PathCh *p,uint32_t parent,int depth){
 int folder;uint64_t size;
 unsigned char name[MAX_NAME+1];
 if(!p||depth>96||used==MAX_ITEMS||!to_bytes(leaf(p),name)||!describe(p,&folder,&size)||size>INT64_MAX-original){free(p);return 0;}
 if(!parent)for(uint32_t i=1;i<=used;i++)
  if(!items[i].parent&&SAME(leaf(items[i].path),leaf(p))){free(p);return 0;}
 uint32_t id=++used;
 items[id]=(Entry){p,size,parent,folder,0};original+=size;
 if(!folder)return 1;
 int ok=1;
#ifdef _WIN32
 PathCh *mask=joined(p,L"*");if(!mask)return 0;
 WIN32_FIND_DATAW data;HANDLE h=FindFirstFileW(mask,&data);
 DWORD error=GetLastError();free(mask);
 if(h==INVALID_HANDLE_VALUE)return error==ERROR_FILE_NOT_FOUND;
 do{
  if(!wcscmp(data.cFileName,L".")||!wcscmp(data.cFileName,L".."))continue;
  if(!collect(joined(p,data.cFileName),id,depth+1)){ok=0;break;}
 }while(FindNextFileW(h,&data));
 if(GetLastError()!=ERROR_NO_MORE_FILES)ok=0;
 FindClose(h);
#else
 DIR *d=opendir(p);if(!d)return 0;
 for(;;){
  errno=0;struct dirent *de=readdir(d);
  if(!de){if(errno)ok=0;break;}
  if(!strcmp(de->d_name,".")||!strcmp(de->d_name,".."))continue;
  if(!collect(joined(p,de->d_name),id,depth+1)){ok=0;break;}
 }
 closedir(d);
#endif
 return ok;
}
static void release(int rollback){
 while(used){
  Entry *e=&items[used--];
  if(rollback&&e->created){
   if(e->folder)RMDIR(e->path);
   else RM(e->path);
  }
  free(e->path);
 }
 free(items);
}
// Direct-mapped index, with the same eviction order for encoder and decoder.
// The checksum narrows the search. The encoder checks the full candidate.
static unsigned slot(uint32_t sum,uint32_t len){
 return (sum^(sum>>16)^len*2654435761u)&(SLOTS-1);
}
static int direct(FILE *f,int profile,uint32_t n){
 int tag=getc(f);uint32_t k;
 return permitted(profile,tag)&&get32(f,&k)&&k&&k<=n&&
        fread(one,1,k,f)==k&&restore_block(tag,k,n);
}
static int recall(FILE*f,unsigned idx,int profile,uint32_t n,uint32_t sum){
 int64_t pos=TELL(f);
 if(pos<0||cache[idx].len!=n||cache[idx].check!=sum||
    SEEK(f,cache[idx].offset,SEEK_SET)||!direct(f,profile,n)||SEEK(f,pos,SEEK_SET))return 0;
 return crc(plain,n)==sum;
}
static void mix(uint32_t x){manifest=manifest*16777619u+x;}
static void metadata(uint32_t parent,uint32_t kind,uint64_t size,unsigned char *name,uint32_t len){
 mix(parent);mix(kind);mix((uint32_t)size);mix((uint32_t)(size>>32));mix(len);mix(crc(name,len));
}
static int store_file(FILE *f,FILE *g,uint64_t size,int profile){
 while(size){
  uint32_t n=size>BLOCK_BYTES?BLOCK_BYTES:(uint32_t)size;size-=n;
  if(fread(plain,1,n,f)!=n)return 0;
  uint32_t sum=crc(plain,n);unsigned idx=slot(sum,n);
  mix(sum);if(!put32(g,sum))return 0;
  if(cache[idx].len==n&&cache[idx].check==sum){
   memcpy(previous,plain,n);
   if(!recall(g,idx,profile,n,sum))return 0;
   if(!memcmp(plain,previous,n)){
    if(putc(7,g)<0)return 0;
    duplicate+=n;continue;
   }
   memcpy(plain,previous,n);
  }
  int tag,k=choose_block(profile,n,&tag);
  cache[idx].offset=TELL(g);cache[idx].len=n;cache[idx].check=sum;
  if(cache[idx].offset<0||putc(tag,g)<0||!put32(g,k)||
     fwrite(tag?one:plain,1,k,g)!=(size_t)k)return 0;
 }
 return getc(f)==EOF&&!ferror(f);
}
static int make_tree(const PathCh *output,int profile,int count,PathCh **paths){
 items=calloc(MAX_ITEMS+1,sizeof(Entry));if(!items)return 0;
 for(int j=0;j<count;j++)if(!collect(joined(NULL,paths[j]),0,0)){release(0);return 0;}
 FILE *g=fresh(output,1);if(!g){release(0);return 0;}
 int ok=write_header(g,profile,original,3)&&put32(g,used);mix(used);
 for(uint32_t i=1;ok&&i<=used;i++){
  Entry e=items[i];unsigned char name[MAX_NAME+1];
  int n=to_bytes(leaf(e.path),name);
  metadata(e.parent,e.folder,e.size,name,n);
  ok=n&&put32(g,e.parent)&&putc(e.folder,g)>=0&&put32(g,e.size)&&put32(g,e.size>>32)&&
     put32(g,n)&&fwrite(name,1,n,g)==(size_t)n;
  if(ok&&!e.folder){
   FILE *f=OPEN(e.path,READ);
   ok=f&&store_file(f,g,e.size,profile);
   if(f)fclose(f);
  }
 }
 if(!put32(g,manifest)||ferror(g))ok=0;
 if(fclose(g))ok=0;
 if(!ok)RM(output);
 else printf("entries=%u bytes=%llu reused_bytes=%llu\n",used,(unsigned long long)original,(unsigned long long)duplicate);
 release(0);return ok;
}
static int load_file(FILE *f,FILE *g,uint64_t size,int profile){
 while(size){
  uint32_t n=size>BLOCK_BYTES?BLOCK_BYTES:(uint32_t)size;size-=n;
  uint32_t sum;if(!get32(f,&sum))return 0;
  unsigned idx=slot(sum,n);mix(sum);
  int64_t pos=TELL(f);if(pos<0)return 0;
  int tag=getc(f);
  if(tag==7){
   if(!recall(f,idx,profile,n,sum))return 0;
   duplicate+=n;
  }else{
   if(tag<0||ungetc(tag,f)==EOF||!direct(f,profile,n)||crc(plain,n)!=sum)return 0;
   cache[idx].offset=pos;cache[idx].len=n;cache[idx].check=sum;
  }
  if(g&&fwrite(plain,1,n,g)!=n)return 0;
 }
 return 1;
}
static int read_tree(FILE *f,FtzHeader *h,const PathCh *dest){
 uint32_t count,check;
 if(!get32(f,&count)||!count||count>MAX_ITEMS||h->size>INT64_MAX)return 0;
 items=calloc(count+1,sizeof(Entry));if(!items)return 0;
 if(dest&&!MKDIR(dest)){release(0);return 0;}
 mix(count);int ok=0;
 for(uint32_t id=1;id<=count;id++){
  uint32_t parent,lo,hi,len;unsigned char name[MAX_NAME+1];PathCh component[MAX_NAME+1];
  if(!get32(f,&parent)||parent>=id||(parent&&!items[parent].folder))goto done;
  int kind=getc(f);
  if((kind!=0&&kind!=1)||!get32(f,&lo)||!get32(f,&hi)||!get32(f,&len)||len>MAX_NAME||
     fread(name,1,len,f)!=len||!from_bytes(name,len,component))goto done;
  uint64_t size=lo|((uint64_t)hi<<32);
  if((kind&&size)||size>h->size-original)goto done;
  original+=size;metadata(parent,kind,size,name,len);
  const PathCh *base=parent?items[parent].path:dest;
  PathCh *p=joined(base,component);
  if(!p)goto done;
  items[++used]=(Entry){p,size,parent,kind,0};
  if(dest&&parent){
   int isdir;uint64_t bytes;
   if(!describe(base,&isdir,&bytes)||!isdir)goto done;
  }
  if(kind){
   if(dest&&!MKDIR(p))goto done;
   items[id].created=dest!=NULL;
  }else{
   FILE *out=dest?fresh(p,0):NULL;
   if(dest&&!out)goto done;
   items[id].created=out!=NULL;
   int pass=load_file(f,out,size,h->profile);
   if(out&&fclose(out))pass=0;
   if(!pass)goto done;
  }
 }
 ok=original==h->size&&get32(f,&check)&&check==manifest&&getc(f)==EOF&&!ferror(f);
done:
 if(ok)printf("entries=%u bytes=%llu reused_bytes=%llu\n",used,(unsigned long long)original,(unsigned long long)duplicate);
 release(!ok);
 if(!ok&&dest)RMDIR(dest);
 return ok;
}

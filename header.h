// FTZ2 and FTZ3: 16 bytes of metadata + 4 bytes CRC32, all integers little endian.
// The reader accepts FTZ1 as well. FTZ3 adds a directory tree after the header.
#ifndef FT_HEADER_H
#define FT_HEADER_H
#include <stdio.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    int version;
    int profile;
    uint64_t size;
} FtzHeader;

static inline uint32_t header_crc(const unsigned char *data) {
    uint32_t x = ~0u;
    for (int i=0; i<16; i++) {
        x ^= data[i];
        for (int j=0; j<8; j++) x=(x>>1)^((x&1)?0xedb88320u:0);
    }
    return ~x;
}

static inline int write_header(FILE *f,int profile,uint64_t size,int version) {
    unsigned char buf[20]={'F','T','Z',(unsigned char)('0'+version),(unsigned char)profile,1,20,0};
    for (int i=0;i<8;i++) buf[8+i]=(unsigned char)(size>>(8*i));
    uint32_t c=header_crc(buf);
    for (int i=0;i<4;i++) buf[16+i]=(unsigned char)(c>>(8*i));
    return fwrite(buf,1,sizeof buf,f)==sizeof buf;
}

// 0 = unrelated stream, -1 = malformed/unsupported header.
static inline int read_header(FILE *f,FtzHeader *h) {
    unsigned char buf[20];
    *h=(FtzHeader){0};
    if (fread(buf,1,4,f)!=4 || memcmp(buf,"FTZ",3)) return 0;
    if (buf[3]=='1') return h->version=1;
    if ((buf[3]!='2' && buf[3]!='3') || fread(buf+4,1,16,f)!=16) return -1;
    uint32_t c=header_crc(buf);
    for (int i=0;i<4;i++) if(buf[16+i]!=(unsigned char)(c>>(8*i))) return -1;
    if(buf[4]<'A'||buf[4]>'D'||buf[5]!=1||buf[6]!=20||buf[7]!=0) return -1;
    h->profile=buf[4];
    for(int i=0;i<8;i++) h->size|=(uint64_t)buf[8+i]<<(8*i);
    return h->version=buf[3]-'0';
}
#endif

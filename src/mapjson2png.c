/* Decoder for png2json-2: zlib-compressed base64 palette indices in JSON. */
#include <png.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

static void die(const char *s){fprintf(stderr,"mapjson2png: %s\n",s);exit(1);}
static int b64(int c){if(c>='A'&&c<='Z')return c-'A';if(c>='a'&&c<='z')return c-'a'+26;if(c>='0'&&c<='9')return c-'0'+52;if(c=='+')return 62;if(c=='/')return 63;return -1;}
int main(int argc,char **argv){
 if(argc!=3){fprintf(stderr,"usage: %s input.json output.png\n",argv[0]);return 2;} FILE *f=fopen(argv[1],"rb");if(!f){perror(argv[1]);return 1;}fseek(f,0,SEEK_END);long length=ftell(f);rewind(f);char *json=malloc((size_t)length+1);if(!json)die("out of memory");if(fread(json,1,length,f)!=(size_t)length)die("cannot read input");fclose(f);json[length]=0;
 char *p=strstr(json,"\"format\":\"png2json-2\",\"width\":");if(!p)die("not png2json-2");p=strstr(p,"\"width\":");unsigned w=strtoul(p+8,&p,10);p=strstr(p,"\"height\":");unsigned h=strtoul(p+9,&p,10);p=strstr(p,"\"palette\":[");if(!p||!w||!h)die("malformed header");p+=11;uint32_t palette[32];int colours=0;while(*p!=']'&&colours<32){palette[colours++]=strtoul(p,&p,10);if(*p==',')p++;else if(*p!=']')die("malformed palette");}p=strstr(p,"\"data\":\"");if(!p)die("missing data");p+=8;char *end=strchr(p,'\"');if(!end)die("unterminated data");size_t encoded=end-p, packed_cap=encoded/4*3+3,packed_n=0;unsigned char *packed=malloc(packed_cap);if(!packed)die("out of memory");
 for(size_t i=0;i<encoded;i+=4){int a=b64(p[i]),b=b64(p[i+1]),c=p[i+2]=='='?0:b64(p[i+2]),d=p[i+3]=='='?0:b64(p[i+3]);if(a<0||b<0||c<0||d<0)die("invalid base64");unsigned v=(a<<18)|(b<<12)|(c<<6)|d;packed[packed_n++]=v>>16;if(p[i+2]!='=')packed[packed_n++]=v>>8;if(p[i+3]!='=')packed[packed_n++]=v;}
 size_t pixels=(size_t)w*h;if(!pixels||pixels/w!=h)die("invalid dimensions");unsigned char *indices=malloc(pixels),*row=malloc((size_t)w*4);if(!indices||!row)die("out of memory");uLong decoded=pixels;if(uncompress(indices,&decoded,packed,packed_n)!=Z_OK||decoded!=pixels)die("invalid compressed data");free(packed);free(json);
 FILE *out=fopen(argv[2],"wb");if(!out){perror(argv[2]);return 1;}png_structp png=png_create_write_struct(PNG_LIBPNG_VER_STRING,NULL,NULL,NULL);png_infop info=png_create_info_struct(png);if(!png||!info||setjmp(png_jmpbuf(png)))die("cannot write PNG");png_init_io(png,out);png_set_IHDR(png,info,w,h,8,PNG_COLOR_TYPE_RGBA,PNG_INTERLACE_NONE,PNG_COMPRESSION_TYPE_DEFAULT,PNG_FILTER_TYPE_DEFAULT);png_write_info(png,info);for(unsigned y=0;y<h;y++){for(unsigned x=0;x<w;x++){uint32_t c=palette[indices[(size_t)y*w+x]];row[4*x]=c>>24;row[4*x+1]=c>>16;row[4*x+2]=c>>8;row[4*x+3]=c;}png_write_row(png,row);}png_write_end(png,NULL);png_destroy_write_struct(&png,&info);fclose(out);free(row);free(indices);return 0;
}

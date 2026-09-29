/* json2png: decoder for the lossless png2json-1 interchange format. */
#include <png.h>
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { FILE *f; int c; } Reader;
static void die(const char *s) { fprintf(stderr, "json2png: %s\\n", s); exit(1); }
static void next(Reader *r) { r->c = fgetc(r->f); }
static void expect(Reader *r, char c) { if (r->c != c) die("malformed JSON"); next(r); }
static void word(Reader *r, const char *s) { while (*s) { expect(r, *s++); } }
static uint32_t number(Reader *r) { uint64_t n=0; if (!isdigit(r->c)) die("expected number"); do { n=n*10+(r->c-'0'); next(r); } while(isdigit(r->c)); if(n>0xffffffffU) die("number out of range"); return (uint32_t)n; }
static void pixel(uint8_t *img, uint32_t w, uint32_t h, int x, int y, uint32_t c) { if(x>=0&&y>=0&&(uint32_t)x<w&&(uint32_t)y<h) { uint8_t *p=img+((size_t)y*w+x)*4; p[0]=c>>24;p[1]=c>>16;p[2]=c>>8;p[3]=c; } }
static void line(uint8_t *img,uint32_t w,uint32_t h,int x0,int y0,int x1,int y1,uint32_t c) { int dx=abs(x1-x0),sx=x0<x1?1:-1,dy=-abs(y1-y0),sy=y0<y1?1:-1,e=dx+dy; for(;;){pixel(img,w,h,x0,y0,c);if(x0==x1&&y0==y1)break;int e2=2*e;if(e2>=dy){e+=dy;x0+=sx;}if(e2<=dx){e+=dx;y0+=sy;}} }
int main(int argc,char **argv) {
 if(argc!=3){fprintf(stderr,"usage: %s input.json output.png\\n",argv[0]);return 2;} FILE *f=fopen(argv[1],"rb");if(!f){perror(argv[1]);return 1;} Reader r={f,0};next(&r);
 word(&r,"{\"format\":\"png2json-1\",\"width\":"); uint32_t w=number(&r); word(&r,",\"height\":");uint32_t h=number(&r);word(&r,",\"palette\":[");
 uint32_t cap=256,n=0,*pal=malloc(cap*sizeof *pal);if(!pal)die("out of memory");while(r.c!=']'){if(n==cap){cap*=2;pal=realloc(pal,cap*sizeof *pal);if(!pal)die("out of memory");}pal[n++]=number(&r);if(r.c==',')next(&r);else if(r.c!=']')die("malformed palette");}word(&r,"],\"commands\":[");
 size_t bytes=(size_t)w*h*4;if(!w||!h||bytes/4/w!=h)die("invalid dimensions");uint8_t *img=calloc(1,bytes);if(!img)die("out of memory for canvas");
 while(r.c!=']'){expect(&r,'[');expect(&r,'\"');int kind=r.c;next(&r);expect(&r,'\"');expect(&r,',');uint32_t id=number(&r);if(id>=n)die("palette ID out of range");expect(&r,',');int x0=(int)number(&r);expect(&r,',');int y0=(int)number(&r); if(kind=='p'){expect(&r,']');pixel(img,w,h,x0,y0,pal[id]);}else if(kind=='l'){expect(&r,',');int x1=(int)number(&r);expect(&r,',');int y1=(int)number(&r);expect(&r,']');line(img,w,h,x0,y0,x1,y1,pal[id]);}else if(kind=='f'){expect(&r,',');int rw=(int)number(&r);expect(&r,',');int rh=(int)number(&r);expect(&r,']');for(int yy=y0;yy<y0+rh;yy++)for(int xx=x0;xx<x0+rw;xx++)pixel(img,w,h,xx,yy,pal[id]);}else die("unknown command"); if(r.c==',')next(&r);else if(r.c!=']')die("malformed commands"); }
 word(&r,"]}");fclose(f);FILE *o=fopen(argv[2],"wb");if(!o){perror(argv[2]);return 1;}png_structp p=png_create_write_struct(PNG_LIBPNG_VER_STRING,NULL,NULL,NULL);png_infop i=png_create_info_struct(p);if(!p||!i||setjmp(png_jmpbuf(p)))die("cannot write PNG");png_init_io(p,o);png_set_IHDR(p,i,w,h,8,PNG_COLOR_TYPE_RGBA,PNG_INTERLACE_NONE,PNG_COMPRESSION_TYPE_DEFAULT,PNG_FILTER_TYPE_DEFAULT);png_write_info(p,i);for(uint32_t y=0;y<h;y++)png_write_row(p,img+(size_t)y*w*4);png_write_end(p,NULL);png_destroy_write_struct(&p,&i);fclose(o);free(img);free(pal);return 0;
}

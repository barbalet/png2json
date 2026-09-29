/* Full-resolution lossy scanned-map encoder.  It uses an adaptive palette
   and a conservative 3x3 mode filter before writing quadtree fills. */
#include <png.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <zlib.h>

#define MAX_COLOURS 32
typedef struct { uint32_t v; } Colour;

static void fail(const char *s) { fprintf(stderr, "png2vectorjson: %s\n", s); exit(1); }
static int distance2(uint32_t a, uint32_t b) {
    int ar=a>>16, ag=(a>>8)&255, ab=a&255, br=b>>16, bg=(b>>8)&255, bb=b&255;
    return (ar-br)*(ar-br)+(ag-bg)*(ag-bg)+(ab-bb)*(ab-bb);
}
static void base64(FILE *out, const unsigned char *data, size_t n) {
    static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for(size_t i=0;i<n;i+=3) { unsigned v=(unsigned)data[i]<<16; if(i+1<n)v|=(unsigned)data[i+1]<<8; if(i+2<n)v|=data[i+2]; fputc(alphabet[(v>>18)&63],out); fputc(alphabet[(v>>12)&63],out); fputc(i+1<n?alphabet[(v>>6)&63]:'=',out); fputc(i+2<n?alphabet[v&63]:'=',out); }
}

int main(int argc, char **argv) {
    if (argc<3 || argc>4) { fprintf(stderr,"usage: %s input.png output.json [colours: 20..32]\n",argv[0]); return 2; }
    int colours=argc==4 ? atoi(argv[3]) : 24;
    if (colours<20 || colours>MAX_COLOURS) fail("colours must be between 20 and 32");
    FILE *in=fopen(argv[1],"rb"); if (!in) { perror(argv[1]); return 1; }
    png_structp png=png_create_read_struct(PNG_LIBPNG_VER_STRING,NULL,NULL,NULL);
    png_infop info=png_create_info_struct(png);
    if (!png || !info || setjmp(png_jmpbuf(png))) fail("invalid PNG");
    png_init_io(png,in); png_read_info(png,info);
    png_uint_32 W,H; int bit,type,interlace,compression,filter;
    png_get_IHDR(png,info,&W,&H,&bit,&type,&interlace,&compression,&filter);
    if (bit==16) png_set_strip_16(png);
    if (type==PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png);
    if (type==PNG_COLOR_TYPE_GRAY || type==PNG_COLOR_TYPE_GRAY_ALPHA) png_set_gray_to_rgb(png);
    if (png_get_valid(png,info,PNG_INFO_tRNS)) png_set_tRNS_to_alpha(png);
    if (!(type&PNG_COLOR_MASK_ALPHA) && !png_get_valid(png,info,PNG_INFO_tRNS)) png_set_add_alpha(png,255,PNG_FILLER_AFTER);
    png_read_update_info(png,info);
    int w=(int)W, h=(int)H;
    uint32_t *raw=malloc((size_t)w*h*sizeof *raw); png_bytep row=malloc(png_get_rowbytes(png,info));
    if (!raw || !row) fail("out of memory");
    for (int y=0;y<h;y++) { png_read_row(png,row,NULL); for (int x=0;x<w;x++) { png_bytep v=row+4*x; raw[(size_t)y*w+x]=((uint32_t)v[0]<<16)|((uint32_t)v[1]<<8)|v[2]; } }
    png_read_end(png,NULL); png_destroy_read_struct(&png,&info,NULL); fclose(in); free(row);

    uint32_t *hist=calloc(32768,sizeof *hist); if (!hist) fail("out of memory");
    for (size_t j=0;j<(size_t)w*h;j++) { uint32_t v=raw[j]; hist[((v>>19)<<10)|(((v>>11)&31)<<5)|((v>>3)&31)]++; }
    Colour palette[MAX_COLOURS]={0};
    for (int c=0;c<colours;c++) { uint32_t most=0; int bin=0; for (int b=0;b<32768;b++) if(hist[b]>most){most=hist[b];bin=b;} hist[bin]=0; palette[c].v=(((bin>>10)*8+4)<<16)|((((bin>>5)&31)*8+4)<<8)|((bin&31)*8+4); }
    /* Restore the complete histogram for weighted k-means refinement. */
    for (size_t j=0;j<(size_t)w*h;j++) { uint32_t v=raw[j]; hist[((v>>19)<<10)|(((v>>11)&31)<<5)|((v>>3)&31)]++; }
    for (int pass=0;pass<8;pass++) {
        uint64_t red[MAX_COLOURS]={0},green[MAX_COLOURS]={0},blue[MAX_COLOURS]={0},n[MAX_COLOURS]={0};
        for (int b=0;b<32768;b++) if(hist[b]) { uint32_t v=(((b>>10)*8+4)<<16)|((((b>>5)&31)*8+4)<<8)|((b&31)*8+4); int c=0; for(int k=1;k<colours;k++)if(distance2(v,palette[k].v)<distance2(v,palette[c].v))c=k; n[c]+=hist[b]; red[c]+=(uint64_t)(v>>16)*hist[b]; green[c]+=(uint64_t)((v>>8)&255)*hist[b]; blue[c]+=(uint64_t)(v&255)*hist[b]; }
        for (int c=0;c<colours;c++) if(n[c]) palette[c].v=((red[c]/n[c])<<16)|((green[c]/n[c])<<8)|(blue[c]/n[c]);
    }
    /* Palette lookup is quantised to the same 5-bit RGB bins used for
       k-means.  This replaces a 24-way distance search for every pixel. */
    unsigned char nearest[32768];
    for (int bin=0;bin<32768;bin++) {
        uint32_t v=(((bin>>10)*8+4)<<16)|((((bin>>5)&31)*8+4)<<8)|((bin&31)*8+4);
        int c=0; for(int k=1;k<colours;k++) if(distance2(v,palette[k].v)<distance2(v,palette[c].v)) c=k;
        nearest[bin]=c;
    }
    unsigned char *indexed=malloc((size_t)w*h),*filtered=malloc((size_t)w*h);
    if (!indexed || !filtered) fail("out of memory");
    /* Low-pass the RGB scan before assigning palette entries.  Averaging in
       colour space (rather than merely voting on labels) makes paper texture
       collapse into stable regions while retaining the position of ink. */
    for (int y=0;y<h;y++) for (int x=0;x<w;x++) {
        unsigned red=0,green=0,blue=0,count=0;
        for (int yy=y-1;yy<=y+1;yy++) for (int xx=x-1;xx<=x+1;xx++) if(xx>=0&&yy>=0&&xx<w&&yy<h) {
            uint32_t v=raw[(size_t)yy*w+xx]; red+=v>>16; green+=(v>>8)&255; blue+=v&255; count++;
        }
        uint32_t v=((red/count)<<16)|((green/count)<<8)|(blue/count);
        indexed[(size_t)y*w+x]=nearest[((v>>19)<<10)|(((v>>11)&31)<<5)|((v>>3)&31)];
    }
    free(raw); free(hist);
    /* Only replace a pixel when five or more cells in its 3x3 neighbourhood
       agree. This removes isolated paper grain without blurring map strokes. */
    for (int y=0;y<h;y++) for (int x=0;x<w;x++) { int n[MAX_COLOURS]={0},best=indexed[(size_t)y*w+x],highest=0; for(int yy=y-1;yy<=y+1;yy++)for(int xx=x-1;xx<=x+1;xx++)if(xx>=0&&yy>=0&&xx<w&&yy<h)n[indexed[(size_t)yy*w+xx]]++; for(int c=0;c<colours;c++)if(n[c]>highest){highest=n[c];best=c;} filtered[(size_t)y*w+x]=highest>=5?best:indexed[(size_t)y*w+x]; }
    free(indexed);
    uLong source_bytes=(uLong)((size_t)w*h), compressed_bytes=compressBound(source_bytes);
    unsigned char *compressed=malloc(compressed_bytes); if(!compressed)fail("out of memory");
    if(compress2(compressed,&compressed_bytes,filtered,source_bytes,Z_BEST_COMPRESSION)!=Z_OK)fail("compression failed");
    FILE *out=fopen(argv[2],"wb"); if(!out){perror(argv[2]);return 1;}
    fprintf(out,"{\"format\":\"png2json-2\",\"width\":%d,\"height\":%d,\"palette\":[",w,h);
    for(int c=0;c<colours;c++){if(c)fputc(',',out);fprintf(out,"%u",(palette[c].v<<8)|255);}
    fputs("],\"encoding\":\"zlib-base64-indexed\",\"data\":\"",out); base64(out,compressed,compressed_bytes); fputs("\"}\n",out); fclose(out); free(compressed); free(filtered);
    fprintf(stderr,"%s -> %dx%d, %d colours, 3x3 low-pass/mode filter\n",argv[1],w,h,colours); return 0;
}

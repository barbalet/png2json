/* Compare same-size PNGs using RGB MAE, PSNR and global luminance SSIM. */
#include <math.h>
#include <png.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct { FILE *f; png_structp png; png_infop info; int w,h; png_bytep row; } Image;
static void die(const char *s) { fprintf(stderr,"pngcompare: %s\n",s); exit(1); }
static Image open_image(const char *name) {
    Image im={0}; int bit,type,interlace,compression,filter; png_uint_32 w,h;
    im.f=fopen(name,"rb"); if(!im.f){perror(name);exit(1);} im.png=png_create_read_struct(PNG_LIBPNG_VER_STRING,NULL,NULL,NULL); im.info=png_create_info_struct(im.png);
    if(!im.png||!im.info||setjmp(png_jmpbuf(im.png))) die("invalid PNG"); png_init_io(im.png,im.f); png_read_info(im.png,im.info);
    png_get_IHDR(im.png,im.info,&w,&h,&bit,&type,&interlace,&compression,&filter); if(bit==16)png_set_strip_16(im.png); if(type==PNG_COLOR_TYPE_PALETTE)png_set_palette_to_rgb(im.png); if(type==PNG_COLOR_TYPE_GRAY||type==PNG_COLOR_TYPE_GRAY_ALPHA)png_set_gray_to_rgb(im.png); if(png_get_valid(im.png,im.info,PNG_INFO_tRNS))png_set_tRNS_to_alpha(im.png); if(!(type&PNG_COLOR_MASK_ALPHA)&&!png_get_valid(im.png,im.info,PNG_INFO_tRNS))png_set_add_alpha(im.png,255,PNG_FILLER_AFTER); png_read_update_info(im.png,im.info); im.w=w;im.h=h;im.row=malloc(png_get_rowbytes(im.png,im.info));if(!im.row)die("out of memory");return im;
}
int main(int argc,char **argv) {
    if(argc!=3){fprintf(stderr,"usage: %s original.png candidate.png\n",argv[0]);return 2;} Image a=open_image(argv[1]),b=open_image(argv[2]); if(a.w!=b.w||a.h!=b.h)die("images must have identical dimensions");
    double abs_error=0,sq_error=0,sum_a=0,sum_b=0,sum_aa=0,sum_bb=0,sum_ab=0; size_t n=(size_t)a.w*a.h;
    for(int y=0;y<a.h;y++){png_read_row(a.png,a.row,NULL);png_read_row(b.png,b.row,NULL);for(int x=0;x<a.w;x++){png_bytep p=a.row+4*x,q=b.row+4*x;for(int c=0;c<3;c++){double e=(double)p[c]-q[c];abs_error+=fabs(e);sq_error+=e*e;} double la=.2126*p[0]+.7152*p[1]+.0722*p[2],lb=.2126*q[0]+.7152*q[1]+.0722*q[2];sum_a+=la;sum_b+=lb;sum_aa+=la*la;sum_bb+=lb*lb;sum_ab+=la*lb;}}
    double ma=abs_error/(3*n), mse=sq_error/(3*n), psnr=mse?10*log10(255.0*255.0/mse):INFINITY, mean_a=sum_a/n,mean_b=sum_b/n,va=sum_aa/n-mean_a*mean_a,vb=sum_bb/n-mean_b*mean_b,cov=sum_ab/n-mean_a*mean_b,c1=6.5025,c2=58.5225,ssim=((2*mean_a*mean_b+c1)*(2*cov+c2))/((mean_a*mean_a+mean_b*mean_b+c1)*(va+vb+c2));
    printf("%dx%d pixels\nRGB MAE: %.3f / 255\nRGB PSNR: %.2f dB\nLuminance SSIM: %.5f\n",a.w,a.h,ma,psnr,ssim); return 0;
}

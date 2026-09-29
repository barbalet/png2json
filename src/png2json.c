/* png2json: lossless, stream-oriented PNG to drawing JSON converter. */
#include <png.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define HASH_BITS 24
#define HASH_SIZE (1U << HASH_BITS)

typedef struct { uint32_t *keys; uint32_t next; FILE *out; int first; } Palette;

static void fail(const char *what) { perror(what); exit(EXIT_FAILURE); }
/* A colour needs both its RGBA value and palette ID, so IDs live in an
   accompanying table rather than being packed into the colour itself. */
static uint32_t *ids;
static uint8_t *occupied;
static uint32_t palette_id(Palette *p, uint32_t rgb) {
    uint32_t i = (rgb * 2654435761U) & (HASH_SIZE - 1);
    while (occupied[i] && p->keys[i] != rgb) i = (i + 1) & (HASH_SIZE - 1);
    if (!occupied[i]) {
        occupied[i] = 1;
        p->keys[i] = rgb; ids[i] = p->next;
        if (!p->first) fputc(',', p->out);
        fprintf(p->out, "%u", rgb);
        p->first = 0;
        return p->next++;
    }
    return ids[i];
}

int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "usage: %s input.png output.json\\n", argv[0]); return 2; }
    FILE *in = fopen(argv[1], "rb"); if (!in) fail(argv[1]);
    char pal_name[] = "/tmp/png2json-palette-XXXXXX", cmd_name[] = "/tmp/png2json-commands-XXXXXX";
    int pfd = mkstemp(pal_name), cfd = mkstemp(cmd_name);
    if (pfd < 0 || cfd < 0) fail("mkstemp");
    FILE *pal = fdopen(pfd, "w+"), *cmd = fdopen(cfd, "w+");
    if (!pal || !cmd) fail("fdopen");
    Palette colors = { calloc(HASH_SIZE, sizeof(uint32_t)), 0, pal, 1 };
    ids = calloc(HASH_SIZE, sizeof(uint32_t));
    occupied = calloc(HASH_SIZE, sizeof(uint8_t));
    if (!colors.keys || !ids || !occupied) { fprintf(stderr, "out of memory allocating palette table\\n"); return 1; }

    png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop info = png_create_info_struct(png);
    if (!png || !info || setjmp(png_jmpbuf(png))) { fprintf(stderr, "invalid PNG: %s\\n", argv[1]); return 1; }
    png_init_io(png, in); png_read_info(png, info);
    png_uint_32 w, h; int bit, type, interlace, compression, filter;
    png_get_IHDR(png, info, &w, &h, &bit, &type, &interlace, &compression, &filter);
    if (bit == 16) png_set_strip_16(png);
    if (type == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png);
    if (type == PNG_COLOR_TYPE_GRAY || type == PNG_COLOR_TYPE_GRAY_ALPHA) png_set_gray_to_rgb(png);
    if (png_get_valid(png, info, PNG_INFO_tRNS)) png_set_tRNS_to_alpha(png);
    if (!(type & PNG_COLOR_MASK_ALPHA) && !png_get_valid(png, info, PNG_INFO_tRNS)) png_set_add_alpha(png, 0xff, PNG_FILLER_AFTER);
    png_read_update_info(png, info);
    png_bytep row = malloc(png_get_rowbytes(png, info)); if (!row) fail("malloc row");
    int first = 1;
    for (png_uint_32 y = 0; y < h; ++y) {
        png_read_row(png, row, NULL);
        for (png_uint_32 x = 0; x < w;) {
            png_bytep q = row + 4 * x;
            uint32_t rgba = ((uint32_t)q[0] << 24) | ((uint32_t)q[1] << 16) | ((uint32_t)q[2] << 8) | q[3];
            png_uint_32 end = x + 1;
            while (end < w && !memcmp(q, row + 4 * end, 4)) ++end;
            uint32_t id = palette_id(&colors, rgba);
            if (!first) fputc(',', cmd); first = 0;
            if (end == x + 1) fprintf(cmd, "[\"p\",%u,%u,%u]", id, x, y);
            else fprintf(cmd, "[\"l\",%u,%u,%u,%u,%u]", id, x, y, end - 1, y);
            x = end;
        }
    }
    png_read_end(png, NULL); png_destroy_read_struct(&png, &info, NULL); fclose(in); free(row);
    fflush(pal); fflush(cmd);
    FILE *out = fopen(argv[2], "wb"); if (!out) fail(argv[2]);
    fprintf(out, "{\"format\":\"png2json-1\",\"width\":%u,\"height\":%u,\"palette\":[", w, h);
    rewind(pal); char buf[1 << 16]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, pal))) fwrite(buf, 1, n, out);
    fputs("],\"commands\":[", out); rewind(cmd);
    while ((n = fread(buf, 1, sizeof buf, cmd))) fwrite(buf, 1, n, out);
    fputs("]}\n", out); fclose(out); fclose(pal); fclose(cmd); unlink(pal_name); unlink(cmd_name);
    fprintf(stderr, "%s: %ux%u, %u palette colours\\n", argv[1], w, h, colors.next);
    free(colors.keys); free(ids); free(occupied); return 0;
}

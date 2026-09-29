CC ?= cc
CFLAGS ?= -O3 -std=c11 -Wall -Wextra -Wpedantic
PNG_CFLAGS := $(shell pkg-config --cflags libpng)
PNG_LIBS := $(shell pkg-config --libs libpng)

all: png2json png2vectorjson json2png mapjson2png pngcompare

png2json: png2json.c
	$(CC) $(CFLAGS) $(PNG_CFLAGS) -o $@ $< $(PNG_LIBS)

png2vectorjson: png2vectorjson.c
	$(CC) $(CFLAGS) $(PNG_CFLAGS) -o $@ $< $(PNG_LIBS) -lz

json2png: json2png.c
	$(CC) $(CFLAGS) $(PNG_CFLAGS) -o $@ $< $(PNG_LIBS)

mapjson2png: mapjson2png.c
	$(CC) $(CFLAGS) $(PNG_CFLAGS) -o $@ $< $(PNG_LIBS) -lz

pngcompare: pngcompare.c
	$(CC) $(CFLAGS) $(PNG_CFLAGS) -o $@ $< $(PNG_LIBS) -lm

clean:
	rm -f png2json png2vectorjson json2png mapjson2png pngcompare

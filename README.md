# png2json

Losslessly represent PNG raster images as compact drawing JSON. The first
implementation uses a palette and horizontal run commands: a run is emitted as
a Bresenham `l` (line) command and isolated pixels as `p` (point) commands.
`json2png` applies the same Bresenham routine to recreate the PNG.

Build with libpng installed:

```sh
make -C src
src/png2json trainingdata/160.png output/160.json
src/json2png output/160.json output/160-rebuilt.png
```

For scanned maps, use the full-resolution perceptual encoder instead:

```sh
src/png2vectorjson trainingdata/160.png output/160-vector.json 24
src/mapjson2png output/160-vector.json output/160-vector.png
src/pngcompare trainingdata/160.png output/160-vector.png
```

It writes `png2json-2`, which preserves the input dimensions, quantises to 20--32 adaptive colours
(24 by default), applies a conservative 3x3 mode filter that removes isolated
paper-grain pixels, then emits adaptive fills, lines, and points. It is
intentionally lossy, but its output is directly comparable to the input.

`mapjson2png` restores the compact `png2json-2` representation. `pngcompare` reports RGB mean absolute error and PSNR plus global luminance
SSIM. For scanned maps, SSIM is the primary guardrail for structure and PSNR
is a useful secondary measure for colour fidelity; compare only equal-size
images.

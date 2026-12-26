/*
 * bo1-textures: Burnout's textures made larger ahead of playing (the toolkit's
 * tools/texture_upscale/prebuild.h).
 *
 * All are RenderWare 3.1 "native textures" for the Xbox: in its texture dictionaries (.dic), in
 * a dictionary at the end of each font (.fnt), at any alignment, and in a font in default.xbe.
 * The files are not compressed, but the levels of a texture are apart. All little endian:
 *
 *   chunk          type 0x15, bytes, version 0x310, then inside it:
 *   chunk          type 1, bytes, version 0x310, then inside it:
 *    0  5 (Xbox), filter and wrap
 *    8  name[32], name of its mask[32]: rubbish after their 0
 *   72  raster format: 0x2000 a palette of 256 colours, 0x8000 levels; 0x0500 8888
 *   76  1 if it has transparency
 *   80  width, height (16 bits each)
 *   84  bits a texel, levels, 4 (a texture), D3D format if compressed (0x0C DXT1, 0x0F DXT5) or 0
 *   88  the palette if it has one: 256 of B, G, R, A
 *   then for each level its bytes (32 bits) and its texels, in the console's own order
 *
 * D3D has the levels one after the other, without the sizes between them. cubemap.dds, the
 * reflections, is a cube, which the renderer does not enlarge.
 */
#include <stdlib.h>
#include <string.h>

#include "files.h"
#include "prebuild.h"

#define NATIVE 0x15u
#define STRUCT 1u
#define VERSION 0x310u
#define XBOX 5u
#define CHUNK 12u               /* a chunk's own header */
#define HEADER 88u
#define PALETTE 1024u

/* t: a native texture's struct, of that many bytes. */
static void native_texture(const uint8_t *t, size_t bytes)
{
    const uint32_t raster = word_at(t + 72), levels = t[85];
    const uint32_t w = half_at(t + 80), h = half_at(t + 82);
    const uint32_t color = t[87] ? t[87] : raster & 0x2000 ? 0x0B : 0;
    const uint32_t format = texture_format(color, levels, w, h);
    size_t at = HEADER, all = 0, palette = PREBUILD_NO_PALETTE;
    uint8_t *flat;
    uint32_t l;

    if ((color != 0x0B && color != 0x0C && color != 0x0E && color != 0x0F) || t[86] != 4
        || !format)
        return;
    flat = (uint8_t *)malloc(bytes);        /* less than the file has */
    if (!flat)
        return;
    if (color == 0x0B)
        at += PALETTE;
    for (l = 0; l < levels; l++) {
        const uint32_t lw = w >> l ? w >> l : 1, lh = h >> l ? h >> l : 1;
        const size_t size = texture_level_bytes(color, lw, lh);

        if (at > bytes || bytes - at < 4 || word_at(t + at) != size || bytes - at - 4 < size)
            goto done;
        memcpy(flat + all, t + at + 4, size);
        all += size;
        at += 4 + size;
    }
    if (color == 0x0B) {
        palette = all;
        memcpy(flat + all, t + HEADER, PALETTE);
        all += PALETTE;
    }
    prebuild_unpacked(flat, all);
    prebuild_texture(format, 0, palette);
done:
    free(flat);
}

static void look(const uint8_t *file, size_t bytes)
{
    size_t at = 0;

    while (bytes - at >= 2 * CHUNK + HEADER) {
        const uint8_t *c = file + at;

        if (*c == NATIVE && word_at(c) == NATIVE && word_at(c + 8) == VERSION
            && word_at(c + 12) == STRUCT && word_at(c + 20) == VERSION && word_at(c + 24) == XBOX) {
            const size_t size = word_at(c + 16);

            if (size >= HEADER && size <= bytes - at - 2 * CHUNK) {
                native_texture(c + 2 * CHUNK, size);
                at += 2 * CHUNK + size;
                continue;
            }
        }
        at++;
    }
}

int main(void)
{
    static const char *const skip[] = { ".wav", ".raw", ".xbw", ".sgd", ".sid", ".hit", ".dff",
                                        NULL };

    return prebuild_main("Burnout", skip, NULL, look);
}

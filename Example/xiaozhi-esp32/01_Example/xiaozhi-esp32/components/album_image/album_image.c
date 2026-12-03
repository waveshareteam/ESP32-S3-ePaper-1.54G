#include "album_image.h"
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "jpeg_decoder.h"
#include "png.h"

static const char *TAG = "album_image";
typedef struct { uint8_t *rgb; unsigned width, height; } image_t;

// Match the reference program's input envelope and bound allocation sizes.
static bool valid_dimensions(unsigned w, unsigned h) {
    return w && h && ((w <= 1600 && h <= 1200) || (w <= 1200 && h <= 1600));
}
static void *image_alloc(size_t size) {
    return heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}
static uint16_t le16(const uint8_t *p) { return p[0] | ((uint16_t)p[1] << 8); }
static uint32_t le32(const uint8_t *p) {
    return le16(p) | ((uint32_t)le16(p + 2) << 16);
}

static esp_err_t decode_bmp(FILE *file, image_t *out) {
    uint8_t header[54];
    if (fread(header, 1, sizeof(header), file) != sizeof(header)) return ESP_FAIL;
    int32_t w = (int32_t)le32(header + 18), h = (int32_t)le32(header + 22);
    if (le16(header) != 0x4d42 || le32(header + 14) < 40 || w <= 0 ||
        !h || h == INT32_MIN || le16(header + 26) != 1 ||
        le16(header + 28) != 24 || le32(header + 30) != 0) return ESP_ERR_NOT_SUPPORTED;
    unsigned height = h < 0 ? (unsigned)-h : (unsigned)h;
    if (!valid_dimensions(w, height)) return ESP_ERR_INVALID_SIZE;
    uint32_t offset = le32(header + 10);
    if (offset < 54 || offset > LONG_MAX || fseek(file, offset, SEEK_SET)) return ESP_FAIL;
    size_t stride = ((size_t)w * 3 + 3) & ~(size_t)3;
    uint8_t *rgb = image_alloc((size_t)w * height * 3);
    uint8_t *row = malloc(stride);
    if (!rgb || !row) { free(rgb); free(row); return ESP_ERR_NO_MEM; }
    for (unsigned y = 0; y < height; ++y) {
        if (fread(row, 1, stride, file) != stride) {
            free(rgb); free(row); return ESP_FAIL;
        }
        uint8_t *dst = rgb + (size_t)(h > 0 ? height - 1 - y : y) * w * 3;
        for (int x = 0; x < w; ++x) {
            dst[x*3] = row[x*3+2]; dst[x*3+1] = row[x*3+1]; dst[x*3+2] = row[x*3];
        }
        if ((y & 15) == 15) vTaskDelay(1);
    }
    free(row);
    *out = (image_t){rgb, (unsigned)w, height};
    return ESP_OK;
}

static esp_err_t decode_jpeg(FILE *file, image_t *out) {
    if (fseek(file, 0, SEEK_END)) return ESP_FAIL;
    long length = ftell(file);
    if (length <= 0 || length > 4*1024*1024 || fseek(file, 0, SEEK_SET)) return ESP_ERR_INVALID_SIZE;
    uint8_t *input = image_alloc(length);
    if (!input) return ESP_ERR_NO_MEM;
    if (fread(input, 1, length, file) != (size_t)length) { free(input); return ESP_FAIL; }
    // Validate segment bounds before the library's header reader touches them.
    // TJpgDec supports baseline JPEG, not progressive SOF2 images.
    bool baseline = false;
    for (size_t offset = 2; offset + 4 <= (size_t)length;) {
        if (input[offset] != 0xff) break;
        unsigned marker = input[offset + 1];
        if (marker == 0xff) { ++offset; continue; }
        unsigned segment = ((unsigned)input[offset+2] << 8) | input[offset+3];
        if (segment < 2 || segment > (size_t)length - offset - 2) break;
        if (marker == 0xc0) { baseline = segment >= 8; break; }
        if (marker == 0xc2 || marker == 0xda || marker == 0xd9) break;
        offset += segment + 2;
    }
    if (!baseline) { free(input); return ESP_ERR_NOT_SUPPORTED; }
    esp_jpeg_image_cfg_t config = {
        .indata = input, .indata_size = length,
        .out_format = JPEG_IMAGE_FORMAT_RGB888, .out_scale = JPEG_IMAGE_SCALE_0,
    };
    esp_jpeg_image_output_t info = {0};
    esp_err_t err = esp_jpeg_get_image_info(&config, &info);
    if (err == ESP_OK && !valid_dimensions(info.width, info.height)) err = ESP_ERR_INVALID_SIZE;
    uint8_t *rgb = NULL;
    if (err == ESP_OK) {
        rgb = image_alloc(info.output_len);
        if (!rgb) err = ESP_ERR_NO_MEM;
        else {
            config.outbuf = rgb; config.outbuf_size = info.output_len;
            err = esp_jpeg_decode(&config, &info);
        }
    }
    free(input);
    if (err != ESP_OK) { free(rgb); return err; }
    *out = (image_t){rgb, info.width, info.height};
    return ESP_OK;
}

typedef struct {
    png_structp png;
    png_infop info;
    uint8_t *rgb;
    png_bytep *rows;
    esp_err_t err;
} png_context_t;

static void png_file_read(png_structp png, png_bytep bytes, png_size_t length) {
    if (fread(bytes, 1, length, png_get_io_ptr(png)) != length) png_error(png, "Truncated PNG");
}

static esp_err_t decode_png(FILE *file, image_t *out) {
    // Keep resources in heap state: locals changed after setjmp are undefined
    // after libpng longjmp. No C++ objects cross the error boundary.
    png_context_t *ctx = calloc(1, sizeof(*ctx));
    if (!ctx) return ESP_ERR_NO_MEM;
    ctx->err = ESP_FAIL;
    ctx->png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!ctx->png) { free(ctx); return ESP_ERR_NO_MEM; }
    ctx->info = png_create_info_struct(ctx->png);
    if (!ctx->info) { png_destroy_read_struct(&ctx->png, NULL, NULL); free(ctx); return ESP_ERR_NO_MEM; }
    if (setjmp(png_jmpbuf(ctx->png))) goto cleanup;
    png_set_read_fn(ctx->png, file, png_file_read);
    png_set_user_limits(ctx->png, 1600, 1600);
    png_read_info(ctx->png, ctx->info);
    unsigned w = png_get_image_width(ctx->png, ctx->info);
    unsigned h = png_get_image_height(ctx->png, ctx->info);
    if (!valid_dimensions(w, h)) { ctx->err = ESP_ERR_INVALID_SIZE; goto cleanup; }
    int type = png_get_color_type(ctx->png, ctx->info);
    int depth = png_get_bit_depth(ctx->png, ctx->info);
    bool transparent = png_get_valid(ctx->png, ctx->info, PNG_INFO_tRNS);
    if (depth == 16) png_set_strip_16(ctx->png);
    if (type == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(ctx->png);
    if (type == PNG_COLOR_TYPE_GRAY && depth < 8) png_set_expand_gray_1_2_4_to_8(ctx->png);
    if (transparent) png_set_tRNS_to_alpha(ctx->png);
    if (type == PNG_COLOR_TYPE_GRAY || type == PNG_COLOR_TYPE_GRAY_ALPHA) png_set_gray_to_rgb(ctx->png);
    if ((type & PNG_COLOR_MASK_ALPHA) || transparent) {
        png_color_16 white = {.red = 255, .green = 255, .blue = 255, .gray = 255};
        png_set_background(ctx->png, &white, PNG_BACKGROUND_GAMMA_SCREEN, 0, 1.0);
    }
    png_set_interlace_handling(ctx->png);
    png_read_update_info(ctx->png, ctx->info);
    if (png_get_channels(ctx->png, ctx->info) != 3 ||
        png_get_rowbytes(ctx->png, ctx->info) != (size_t)w * 3) goto cleanup;
    ctx->rgb = image_alloc((size_t)w * h * 3);
    ctx->rows = malloc((size_t)h * sizeof(*ctx->rows));
    if (!ctx->rgb || !ctx->rows) { ctx->err = ESP_ERR_NO_MEM; goto cleanup; }
    for (unsigned y = 0; y < h; ++y) ctx->rows[y] = ctx->rgb + (size_t)y * w * 3;
    png_read_image(ctx->png, ctx->rows);
    png_read_end(ctx->png, NULL);
    *out = (image_t){ctx->rgb, w, h};
    ctx->rgb = NULL;
    ctx->err = ESP_OK;
cleanup:;
    esp_err_t err = ctx->err;
    free(ctx->rows); free(ctx->rgb);
    png_destroy_read_struct(&ctx->png, &ctx->info, NULL);
    free(ctx);
    return err;
}

// Floyd-Steinberg diffusion, matching the reference's nearest-color palette
// and clipping. Panel codes differ from palette indices (red=3, green=6).
static const uint8_t palette[6][3] = {
    {0,0,0}, {255,255,255}, {255,0,0}, {0,255,0}, {0,0,255}, {255,255,0}
};
static const uint8_t panel_code[6] = {0,1,3,6,5,2};
static void diffuse(uint8_t *pixel, const int error[3], int weight) {
    for (int c = 0; c < 3; ++c) {
        int value = pixel[c] + error[c] * weight / 16;
        pixel[c] = value < 0 ? 0 : value > 255 ? 255 : value;
    }
}
static void dither_pack(uint8_t *rgb, uint8_t *packed, unsigned w, unsigned h) {
    size_t stride = (w + 1) / 2;
    memset(packed, 0x11, stride * h);
    for (unsigned y = 0; y < h; ++y) {
        for (unsigned x = 0; x < w; ++x) {
            uint8_t *pixel = rgb + ((size_t)y * w + x) * 3;
            int best = 0, distance = INT_MAX;
            for (int i = 0; i < 6; ++i) {
                int d = 0;
                for (int c = 0; c < 3; ++c) { int delta = pixel[c] - palette[i][c]; d += delta * delta; }
                if (d < distance) { best = i; distance = d; }
            }
            int error[3];
            for (int c = 0; c < 3; ++c) error[c] = pixel[c] - palette[best][c];
            uint8_t *byte = packed + y * stride + x / 2;
            if (x & 1) *byte = (*byte & 0xf0) | panel_code[best];
            else *byte = (*byte & 0x0f) | (panel_code[best] << 4);
            if (x + 1 < w) diffuse(pixel + 3, error, 7);
            if (y + 1 < h) {
                if (x) diffuse(pixel + w*3 - 3, error, 3);
                diffuse(pixel + w*3, error, 5);
                if (x + 1 < w) diffuse(pixel + w*3 + 3, error, 1);
            }
        }
        if ((y & 15) == 15) vTaskDelay(1);
    }
}

esp_err_t album_image_load(const char *path, uint8_t *packed, size_t size, unsigned w, unsigned h) {
    if (!path || !packed || !valid_dimensions(w, h) || size < (size_t)((w+1)/2)*h) return ESP_ERR_INVALID_ARG;
    FILE *file = fopen(path, "rb");
    if (!file) return ESP_ERR_NOT_FOUND;
    uint8_t signature[8];
    size_t count = fread(signature, 1, sizeof(signature), file);
    rewind(file);
    image_t image = {0};
    esp_err_t err = ESP_ERR_NOT_SUPPORTED;
    if (count >= 2 && signature[0] == 'B' && signature[1] == 'M') err = decode_bmp(file, &image);
    else if (count >= 2 && signature[0] == 0xff && signature[1] == 0xd8) err = decode_jpeg(file, &image);
    else if (count == 8 && !png_sig_cmp(signature, 0, 8)) err = decode_png(file, &image);
    fclose(file);
    if (err != ESP_OK) { ESP_LOGW(TAG, "Cannot decode %s: %s", path, esp_err_to_name(err)); return err; }
    uint8_t *scaled = image.rgb;
    if (image.width != w || image.height != h) {
        scaled = image_alloc((size_t)w * h * 3);
        if (!scaled) { free(image.rgb); return ESP_ERR_NO_MEM; }
        for (unsigned y = 0; y < h; ++y) {
            unsigned sy = y * image.height / h;
            for (unsigned x = 0; x < w; ++x) {
                unsigned sx = x * image.width / w;
                memcpy(scaled + ((size_t)y*w+x)*3, image.rgb + ((size_t)sy*image.width+sx)*3, 3);
            }
            if ((y & 15) == 15) vTaskDelay(1);
        }
        free(image.rgb);
    }
    dither_pack(scaled, packed, w, h);
    free(scaled);
    return ESP_OK;
}

#include "bing.h"

#include <stdio.h>
#include <string.h>

#include "cJSON.h"
#include "esp32s3/rom/tjpgd.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_timer.h"

enum { W = 240, H = 160, JPEG_LIMIT = 192 * 1024, WORK_SIZE = 4096 };

// Only the fixed archive path and a validated Bing thumbnail path reach here.
static size_t download(const char *host, const char *path, uint8_t *buf, size_t limit)
{
    char url[192];
    int len = snprintf(url, sizeof(url), "https://%s%s", host, path);
    if (len <= 0 || len >= sizeof(url)) return 0;

    const esp_http_client_config_t config = {
        .url = url,
        .user_agent = "PixelPom/1.0",
        .crt_bundle_attach = esp_crt_bundle_attach,
        .disable_auto_redirect = true,
        .timeout_ms = 5000,
        .buffer_size = 1024,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) return 0;
    esp_http_client_set_header(client, "Accept-Language", "zh-CN");
    esp_http_client_set_header(client, "Accept-Encoding", "identity");
    const int64_t deadline = esp_timer_get_time() + 15000000;
    size_t used = 0;
    if (esp_http_client_open(client, 0) == ESP_OK) {
        int64_t declared = esp_http_client_fetch_headers(client);
        if (declared >= 0 && declared <= limit && esp_http_client_get_status_code(client) == 200) {
            // Read at least once even if the entire body arrived with the headers.
            while (used < limit && esp_timer_get_time() < deadline) {
                size_t chunk = limit - used;
                if (chunk > 1024) chunk = 1024;
                int count = esp_http_client_read(client, (char *)buf + used, chunk);
                if (count <= 0) break;
                used += count;
                if (esp_http_client_is_complete_data_received(client)) break;
            }
            if (!esp_http_client_is_complete_data_received(client) || (declared && used != declared)) used = 0;
        }
    }
    esp_http_client_cleanup(client);
    return used;
}

static bool thumbnail_path(const char *json, int archive_date, char path[160])
{
    static const char prefix[] = "/th?id=OHR.";
    // Bing's zh-CN archive labels each photo with its UTC+8 enddate. A stale
    // response just after midnight must not occupy today's flash slot.
    char today[9];
    if (snprintf(today, sizeof(today), "%d", archive_date) != 8) return false;
    cJSON *root = cJSON_Parse(json);
    cJSON *item = cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(root, "images"), 0);
    const char *base = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(item, "urlbase"));
    const char *date = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(item, "enddate"));
    bool ok = false;
    if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(item, "wp")) &&
        date && !strcmp(date, today) && base && strncmp(base, prefix, sizeof(prefix) - 1) == 0) {
        const char *id = base + sizeof(prefix) - 1;
        size_t len = strspn(id, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-");
        if (len > 0 && len <= 120 && id[len] == '\0') {
            snprintf(path, 160, "%s_640x360.jpg", base);
            ok = true;
        }
    }
    cJSON_Delete(root);
    return ok;
}

typedef struct {
    const uint8_t *source;
    size_t remaining;
    uint16_t *pixels;
    size_t written;
} frame_t;

static UINT read_block(JDEC *decoder, BYTE *dest, UINT count)
{
    frame_t *frame = decoder->device;
    if (count > frame->remaining) count = frame->remaining;
    if (dest) memcpy(dest, frame->source, count);  // null means skip
    frame->source += count;
    frame->remaining -= count;
    return count;
}

static int tone(int value, int light, int bias)
{
    int v = value + (value - light) / 4 + (light - 128) / 9 + bias;
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    return ((v * 6 + 127) / 255) * 33;
}

static uint16_t quantize(const BYTE *rgb, unsigned x, unsigned y)
{
    // Ordered dithering keeps gradients legible on the small display. Leave
    // headroom for the white clock and lift dark areas toward indigo.
    static const int8_t bayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    int bias = (2 * bayer[(y & 3) * 4 + (x & 3)] - 15) * 3 / 4;
    int light = (3 * rgb[0] + 6 * rgb[1] + rgb[2]) / 10;
    int r = tone(rgb[0], light, bias) + 8;
    int g = tone(rgb[1], light, bias) + 6;
    int b = tone(rgb[2], light, bias) + 18 - light / 20;
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

static UINT draw_block(JDEC *decoder, void *block, JRECT *rect)
{
    frame_t *frame = decoder->device;
    const BYTE *rgb = block;
    if (rect->right >= 320 || rect->bottom >= 180) return 0;
    // The ROM halves 640x360 to 320x180. Crop to 270x180 and keep eight
    // samples in every nine on each axis, directly into the final buffer.
    for (unsigned sy = rect->top; sy <= rect->bottom; sy++) {
        for (unsigned sx = rect->left; sx <= rect->right; sx++, rgb += 3) {
            if (sx < 25 || sx >= 295 || (sx - 25) % 9 == 4 || sy % 9 == 4) continue;
            unsigned x = ((sx - 25) * 8 + 4) / 9;
            unsigned y = (sy * 8 + 4) / 9;
            frame->pixels[y * W + x] = quantize(rgb, x, y);
            frame->written++;
        }
    }
    return 1;
}

static bool decode_jpeg(uint8_t *buf, size_t len, uint16_t *pixels)
{
    if (len < 4 || buf[0] != 0xff || buf[1] != 0xd8 ||
        buf[len - 2] != 0xff || buf[len - 1] != 0xd9) return false;
    JDEC decoder;
    frame_t frame = { .source = buf, .remaining = len, .pixels = pixels };
    return jd_prepare(&decoder, read_block, buf + JPEG_LIMIT, WORK_SIZE, &frame) == JDR_OK &&
           decoder.width == 640 && decoder.height == 360 &&
           jd_decomp(&decoder, draw_block, 1) == JDR_OK && frame.written == W * H;
}

bool bing_fetch(uint16_t *pixels, int archive_date)
{
    static const char *const hosts[] = { "www.bing.com", "cn.bing.com" };
    static const char archive[] = "/HPImageArchive.aspx?format=js&idx=0&n=1&mkt=zh-CN";
    if (!pixels) return false;
    uint8_t *buf = heap_caps_malloc(JPEG_LIMIT + WORK_SIZE, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!buf) return false;
    bool ok = false;
    char path[160], previous[160] = {0};
    /* A 200 can contain a stale archive, an HTML page or an undecodable JPEG.
     * Try the other fixed host at both stages. Avoid retrying the same image
     * twice if the alternate archive names the very same photo. */
    for (int source = 0; source < 2 && !ok; ++source) {
        size_t len = download(hosts[source], archive, buf, 8192);
        buf[len] = '\0';
        if (!len || !thumbnail_path((char *)buf, archive_date, path) || !strcmp(path, previous))
            continue;
        strcpy(previous, path);
        for (int attempt = 0; attempt < 2 && !ok; ++attempt) {
            len = download(hosts[source ^ attempt], path, buf, JPEG_LIMIT);
            ok = decode_jpeg(buf, len, pixels);
        }
    }
    heap_caps_free(buf);
    return ok;
}

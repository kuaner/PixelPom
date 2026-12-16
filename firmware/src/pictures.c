#include "pictures.h"
#include "config.h"
#include "esp_heap_caps.h"
#include "esp_partition.h"
#include "esp_bsp.h"
#include <string.h>

/* Two alternating erase-aligned slots for each image. A power loss while
 * updating leaves the older CRC-checked slot readable. The header goes last. */
#define MAGIC 0x504f4d31u
#define SLOT (20 * 4096)
typedef struct {
    uint32_t magic, generation, crc, date;
} header_t;
typedef struct {
    header_t current;
    uint16_t *pixels;
} cache_t;
static cache_t cache[2];
static const esp_partition_t *storage;
extern const uint16_t scenes[] asm("_binary_scenes_bin_start");
static unsigned offset(int scene, unsigned generation) {
    return ((scene - CUSTOM) * 2 + (generation & 1)) * SLOT;
}
void pictures_init(void) {
    storage = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "storage");
    if (!storage || storage->size < 4 * SLOT) {
        storage = NULL;
        return;
    }
    for (int s = CUSTOM; s <= BING; s++) {
        cache_t *c = cache + (s - CUSTOM);
        c->pixels = heap_caps_malloc(PIC_SIZE, MALLOC_CAP_SPIRAM);
        if (!c->pixels)
            continue;
        header_t h[2] = {0};
        for (int i = 0; i < 2; i++) {
            if (esp_partition_read(storage, offset(s, i), &h[i], sizeof(header_t)) != ESP_OK ||
                h[i].magic != MAGIC || (h[i].generation & 1) != i)
                h[i].generation = 0;
        }
        int i = h[1].generation > h[0].generation;
        for (int k = 0; k < 2; k++, i ^= 1) {
            if (h[i].generation &&
                esp_partition_read(storage, offset(s, i) + sizeof(header_t), c->pixels, PIC_SIZE) ==
                    ESP_OK &&
                picture_crc(c->pixels, PIC_SIZE) == h[i].crc) {
                c->current = h[i];
                break;
            }
        }
    }
}
bool store_picture(int scene, const uint16_t *image, int date) {
    if (!storage || scene < CUSTOM || scene > BING)
        return false;
    cache_t *c = &cache[scene - CUSTOM];
    if (!c->pixels)
        return false;
    header_t h = {MAGIC, c->current.generation + 1, picture_crc(image, PIC_SIZE), date};
    if (c->current.generation && h.crc == c->current.crc && date == c->current.date)
        return true;
    unsigned pos = offset(scene, h.generation);
    if (esp_partition_erase_range(storage, pos, SLOT) != ESP_OK)
        return false;
    /* Avoid thousands of tiny PSRAM-to-flash writes while the cache is disabled. */
    uint8_t block[512];
    for (int i = 0; i < PIC_SIZE; i += sizeof(block)) {
        memcpy(block, (const uint8_t *)image + i, sizeof(block));
        if (esp_partition_write(storage, pos + sizeof(h) + i, block, sizeof(block)) != ESP_OK)
            return false;
    }
    if (esp_partition_write(storage, pos, &h, sizeof(h)) != ESP_OK)
        return false;
    bsp_display_lock(0);
    memcpy(c->pixels, image, PIC_SIZE);
    c->current = h;
    bsp_display_unlock();
    return true;
}
int picture_date(int scene) {
    return scene >= CUSTOM && scene <= BING ? cache[scene - CUSTOM].current.date : 0;
}
uint32_t picture_revision(int scene) {
    return scene >= CUSTOM && scene <= BING ? cache[scene - CUSTOM].current.generation : 0;
}
const uint16_t *scene_pixels(int scene) {
    if (scene >= 0 && scene < LOCAL_SCENES)
        return scenes + scene * PIXELS;
    return picture_date(scene) ? cache[scene - CUSTOM].pixels : scenes;
}

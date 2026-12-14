#pragma once

#include <stdbool.h>
#include <stdint.h>

// Blocking HTTPS + JPEG decode. archive_date is YYYYMMDD in UTC+8.
// Supply 240 * 160 fresh RGB565 words in host byte order. Publish only on true.
bool bing_fetch(uint16_t *pixels, int archive_date);

#pragma once
#include "desk.h"
void pictures_init(void);
bool store_picture(int scene, const uint16_t *image, int date);
const uint16_t *scene_pixels(int scene);
int picture_date(int scene);
uint32_t picture_revision(int scene);

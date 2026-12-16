// Copyright © Charlie Howard 2026 All rights reserved
#pragma once
#include <lvgl.h>

void uiBuild(lv_obj_t* scr);
bool uiSliding();

struct ThemeColours {
  uint32_t bgOuter, bgCentre, menuBg, text, icon, btnMain, btnDark, btnPressed, value;
};
ThemeColours uiTheme();

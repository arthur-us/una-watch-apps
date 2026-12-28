#include <new>

#include "gui/BlocApp.hpp"

#include "SDK/GUI/LVGL/Draw.hpp"

LV_FONT_DECLARE(poppins_14)

namespace {
alignas(BlocApp) uint8_t sStorage[sizeof(BlocApp)];
}

extern "C" const lv_font_t* una_lvgl_default_font(void)
{
    return &poppins_14;
}

extern "C" void una_lvgl_app_init(void)
{
    SDK::LVGL::Draw::init();
    new (sStorage) BlocApp();
}

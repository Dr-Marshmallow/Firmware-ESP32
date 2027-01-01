/**
 * Configurazione di LVGL 9.6.
 * Contiene solo le opzioni diverse dai valori predefiniti: per l'elenco
 * completo vedi lv_conf_template.h nella libreria.
 */
#ifndef LV_CONF_H
#define LV_CONF_H

/* Usa malloc/printf di sistema: su ESP32 i blocchi grandi finiscono in PSRAM. */
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CLIB
#define LV_USE_STDLIB_STRING LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB

/* Arcobaleno della barra dei colori nell'app LED. */
#define LV_GRADIENT_MAX_STOPS 7

#define LV_USE_LOG 1
#define LV_LOG_LEVEL LV_LOG_LEVEL_WARN

/* Font di riserva dei font ui_font_* (ASCII e icone). */
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_MONTSERRAT_48 1

#define LV_USE_THEME_DEFAULT 1
#define LV_THEME_DEFAULT_DARK 1

#define LV_BUILD_EXAMPLES 0
#define LV_BUILD_DEMOS 0

#endif /* LV_CONF_H */

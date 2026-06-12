#include "keypad_modal.h"
#include "ui.h"
#include "ui_mode.h"
#include "cat/cat.h"
#include "esp_log.h"
#include "settings.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static const char *TAG __attribute__((unused)) = "keypad_modal";

static lv_obj_t *s_modal = NULL;
static lv_obj_t *s_ta    = NULL;
static lv_obj_t *s_btnm  = NULL;
static bool      s_open  = false;
static uint8_t   s_layout = 0; // 0=Phone (123 top), 1=Tenkey (789 top)

static const char *btnm_tenkey[] = {

    "7", "8", "9", "Delete", "\n",
    "4", "5", "6", "Clear", "\n",
    "1", "2", "3", "Phone", "\n",
    "Cancel", "0", ".", "OK", ""
};

static const char *btnm_phone[] = {
    "1", "2", "3", "Delete", "\n",
    "4", "5", "6", "Clear", "\n",
    "7", "8", "9", "Ten Key", "\n",
    "Cancel", "0", ".", "OK", ""
};

static uint32_t parse_freq(const char *s)
{
    char digits[32] = {0};
    int dot_count = 0;

    for (int i = 0, j = 0; s[i] && j < 31; i++) {
        if (s[i] == '.') {
            dot_count++;
        } else {
            digits[j++] = s[i];
        }
    }

    if (dot_count == 0) {
        int len = strlen(digits);
        long val = atol(digits);
        if (len <= 2) return (uint32_t)val * 1000000;
        if (len <= 5) return (uint32_t)val * 1000;
        return (uint32_t)val;
    } else if (dot_count == 1) {
        // Assume MHz.Part
        return (uint32_t)(atof(s) * 1000000.0 + 0.5);
    } else {
        // Two dots: MHz.Part.Hundreds
        unsigned int m = 0, k = 0, h = 0;
        char *p1 = strchr(s, '.');
        char *p2 = p1 ? strchr(p1 + 1, '.') : NULL;

        if (p1 && p2) {
            m = (unsigned int)atoi(s);
            k = (unsigned int)atoi(p1 + 1);
            h = (unsigned int)atoi(p2 + 1);
            return (uint32_t)(m * 1000000 + k * 1000 + h * 10);
        }
        return (uint32_t)(atof(s) * 1000000.0 + 0.5); // Fallback
    }
}

static void btnm_event_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    uint32_t id = lv_btnmatrix_get_selected_btn(obj);
    const char *txt = lv_btnmatrix_get_btn_text(obj, id);
    if (!txt) return;

    if (strcmp(txt, "Delete") == 0) {
        lv_textarea_delete_char(s_ta);
    } else if (strcmp(txt, "Clear") == 0) {
        lv_textarea_set_text(s_ta, "");
    } else if (strcmp(txt, "Cancel") == 0) {
        lv_obj_add_flag(s_modal, LV_OBJ_FLAG_HIDDEN);
        s_open = false;
    } else if (strcmp(txt, "OK") == 0) {
        uint32_t freq = parse_freq(lv_textarea_get_text(s_ta));
        if (freq >= 1000000 && freq <= 60000000) {
            if (cat_set_frequency(freq) == ESP_OK) ui_update_frequency(freq);
        }
        lv_obj_add_flag(s_modal, LV_OBJ_FLAG_HIDDEN);
        s_open = false;
    } else if (strcmp(txt, "Ten Key") == 0 || strcmp(txt, "Phone") == 0) {
        s_layout = (s_layout == 0) ? 1 : 0;
        settings_set_keypad_layout(s_layout);
        lv_btnmatrix_set_map(s_btnm, (s_layout == 0) ? btnm_phone : btnm_tenkey);
    } else if (strcmp(txt, ".") == 0) {
        // Auto-pad to 3 decimals when '.' is pressed
        const char *curr = lv_textarea_get_text(s_ta);
        if (strchr(curr, '.') == NULL) {
            lv_textarea_add_text(s_ta, ".");
        } else {
            // If first dot exists, add zeros then the second dot
            const char *last_dot = strrchr(curr, '.');
            int pos = (int)(last_dot - curr);
            int len = strlen(curr);
            int digits_before_dot = len - pos - 1;
            for (int i = 0; i < (3 - digits_before_dot); i++) {
                lv_textarea_add_text(s_ta, "0");
            }
            lv_textarea_add_text(s_ta, ".");
        }
    } else {
        lv_textarea_add_text(s_ta, txt);
    }
}

static void modal_build(void)
{
    if (s_modal) return;
    s_modal = lv_obj_create(lv_screen_active());
    lv_obj_set_size(s_modal, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(s_modal, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(s_modal, LV_OPA_70, 0);
    lv_obj_add_flag(s_modal, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *panel = lv_obj_create(s_modal);
    lv_obj_set_size(panel, 900, 680);
    lv_obj_center(panel);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x1c2128), 0);

    s_ta = lv_textarea_create(panel);
    lv_obj_set_size(s_ta, 840, 80);
    lv_obj_align(s_ta, LV_ALIGN_TOP_MID, 0, 10);
    lv_textarea_set_one_line(s_ta, true);
    lv_obj_set_style_text_font(s_ta, &lv_font_montserrat_32, 0);

    s_btnm = lv_btnmatrix_create(panel);
    lv_obj_set_size(s_btnm, 840, 500); // Bigger button matrix
    lv_obj_align(s_btnm, LV_ALIGN_BOTTOM_MID, 0, -10);
    //lv_btnmatrix_set_map(s_btnm, btnm_phone);
    lv_obj_add_event_cb(s_btnm, btnm_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_set_style_text_font(s_btnm, &lv_font_montserrat_32, 0);
}

void keypad_modal_init(void) { modal_build(); }

void keypad_modal_show(void)
{
    if (s_open) return;
    modal_build();
    lv_textarea_set_text(s_ta, "");

    qmx_settings_t s;
    settings_load_all(&s);
    s_layout = s.keypad_layout;
    lv_btnmatrix_set_map(s_btnm, (s_layout == 0) ? btnm_phone : btnm_tenkey);

    lv_obj_clear_flag(s_modal, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_modal);
    s_open = true;
}


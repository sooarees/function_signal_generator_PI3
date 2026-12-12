#include "generator_ui.h"
#include "generator_model.h"
#include "lvgl.h"

#define BACKGROUND 0xF1F5F9
#define PAPER      0xFFFFFF
#define INK        0x172B3A
#define MUTED      0x64748B
#define BORDER     0xCBD5E1
#define ACCENT     0x0F766E
#define ACCENT_DARK 0x115E59
#define ACCENT_PALE 0xDDF3EE

static generator_model_t model;
static lv_obj_t *home_panel;
static lv_obj_t *home_status;
static lv_obj_t *adjust_panel;
static lv_obj_t *wave_buttons[GENERATOR_WAVE_COUNT];
static lv_obj_t *wave_lines[GENERATOR_WAVE_COUNT];
static lv_obj_t *wave_labels[GENERATOR_WAVE_COUNT];
static lv_obj_t *parameter_buttons[GENERATOR_PARAMETER_COUNT];
static lv_obj_t *parameter_values[GENERATOR_PARAMETER_COUNT];
static lv_obj_t *adjust_title;
static lv_obj_t *adjust_wave;
static lv_obj_t *adjust_value;
static lv_obj_t *minimum_label;
static lv_obj_t *maximum_label;
static lv_obj_t *step_label;
static lv_obj_t *slider;
static const char *wave_names[] = {"Senoide", "Quadrada", "Triangular", "Serra"};

/* Point arrays stay alive for the lifetime of the line widgets. */
static const lv_point_precise_t sine_points[] = {
    {0, 9}, {4, 4}, {8, 1}, {12, 1}, {16, 4}, {20, 9},
    {24, 14}, {28, 17}, {32, 17}, {36, 14}, {40, 9}
};
static const lv_point_precise_t square_points[] = {
    {0, 16}, {0, 2}, {20, 2}, {20, 16}, {40, 16}, {40, 2}
};
static const lv_point_precise_t triangle_points[] = {{0, 16}, {10, 2}, {30, 16}, {40, 2}};
static const lv_point_precise_t saw_points[] = {{0, 16}, {20, 2}, {20, 16}, {40, 2}, {40, 16}};
static const lv_point_precise_t *const wave_points[] = {
    sine_points, square_points, triangle_points, saw_points
};
static const uint32_t wave_point_counts[] = {11, 6, 4, 5};

static void style_box(lv_obj_t *object, uint32_t background, int32_t radius)
{
    lv_obj_set_style_pad_all(object, 0, 0);
    lv_obj_set_style_bg_color(object, lv_color_hex(background), 0);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(object, radius, 0);
    lv_obj_set_style_border_width(object, 0, 0);
    lv_obj_set_style_shadow_width(object, 0, 0);
    lv_obj_remove_flag(object, LV_OBJ_FLAG_SCROLLABLE);
}

static lv_obj_t *make_label(lv_obj_t *parent, const char *text,
                            const lv_font_t *font, uint32_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    return label;
}

static lv_obj_t *make_button(lv_obj_t *parent, int32_t x, int32_t y,
                             int32_t width, int32_t height, uint32_t background)
{
    lv_obj_t *button = lv_button_create(parent);
    style_box(button, background, 8);
    lv_obj_set_pos(button, x, y);
    lv_obj_set_size(button, width, height);
    lv_obj_set_style_bg_color(button, lv_color_hex(0xE2E8F0), LV_STATE_PRESSED);
    return button;
}

static void format_value(generator_parameter_t parameter, int32_t value,
                          char *text, size_t size)
{
    if (parameter == GENERATOR_FREQUENCY) {
        lv_snprintf(text, size, "%ld Hz", (long)value);
    } else if (parameter == GENERATOR_DUTY) {
        lv_snprintf(text, size, "%ld%%", (long)value);
    } else {
        const int32_t magnitude = value < 0 ? -value : value;
        const char *sign = value < 0 ? "-" :
                           (parameter == GENERATOR_OFFSET && value > 0 ? "+" : "");
        lv_snprintf(text, size, "%s%ld.%ld %s", sign,
                    (long)(magnitude / 10), (long)(magnitude % 10),
                    parameter == GENERATOR_AMPLITUDE ? "Vpp" : "V");
    }
}

static void refresh_home(void)
{
    for (unsigned index = 0; index < GENERATOR_WAVE_COUNT; index++) {
        const bool selected = model.wave == (generator_wave_t)index;
        lv_obj_set_style_bg_color(wave_buttons[index],
            lv_color_hex(selected ? ACCENT_PALE : PAPER), LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(wave_buttons[index],
            lv_color_hex(selected ? ACCENT : BORDER), 0);
        lv_obj_set_style_line_color(wave_lines[index],
            lv_color_hex(selected ? ACCENT : MUTED), 0);
        lv_obj_set_style_text_color(wave_labels[index],
            lv_color_hex(selected ? ACCENT_DARK : MUTED), 0);
    }
    for (unsigned index = 0; index < GENERATOR_PARAMETER_COUNT; index++) {
        const bool enabled = generator_parameter_enabled(&model, (generator_parameter_t)index);
        char text[24];
        format_value((generator_parameter_t)index, model.values[index], text, sizeof(text));
        lv_label_set_text(parameter_values[index], enabled ? text : "So na quadrada");
        lv_obj_set_style_text_font(parameter_values[index],
            enabled ? &lv_font_montserrat_20 : &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(parameter_values[index],
            lv_color_hex(enabled ? INK : MUTED), 0);
        if (enabled) lv_obj_remove_state(parameter_buttons[index], LV_STATE_DISABLED);
        else lv_obj_add_state(parameter_buttons[index], LV_STATE_DISABLED);
    }
}

static bool show_frequency_duty_warning(void)
{
    if ((model.parameter != GENERATOR_FREQUENCY) || (model.wave != GENERATOR_SQUARE)) {
        return false;
    }
    const int32_t minimum = (int32_t)signal_control_square_min_duty_percent((uint32_t)model.draft);
    const int32_t maximum = 100 - minimum;
    const int32_t duty = model.values[GENERATOR_DUTY];
    if ((duty >= minimum) && (duty <= maximum)) {
        return false;
    }
    lv_label_set_text_fmt(step_label, "Duty precisa ser %ld a %ld%%", (long)minimum, (long)maximum);
    lv_obj_align(step_label, LV_ALIGN_TOP_MID, 0, 173);
    return true;
}

static void refresh_adjustment(bool update_slider)
{
    char text[24];
    format_value(model.parameter, model.draft, text, sizeof(text));
    lv_label_set_text(adjust_value, text);
    lv_obj_align(adjust_value, LV_ALIGN_TOP_MID, 0, 66);
    if (update_slider) lv_slider_set_value(slider, generator_slider_position(&model), LV_ANIM_OFF);
    if (model.parameter == GENERATOR_FREQUENCY) {
        if (!show_frequency_duty_warning()) {
            lv_label_set_text_fmt(step_label, "Passo: %ld Hz", (long)generator_edit_step(&model));
        }
    } else if (model.parameter == GENERATOR_AMPLITUDE) {
        lv_label_set_text(step_label, "Passo: 0.1 Vpp");
    } else if (model.parameter == GENERATOR_OFFSET) {
        lv_label_set_text(step_label, "Passo: 0.1 V");
    } else {
        lv_label_set_text(step_label, "Passo: 1%");
    }
    lv_obj_align(step_label, LV_ALIGN_TOP_MID, 0, 173);
}

static void select_wave(lv_event_t *event)
{
    const int32_t previous_duty = model.values[GENERATOR_DUTY];
    if (generator_select_wave(&model, (generator_wave_t)(uintptr_t)lv_event_get_user_data(event))) {
        lv_label_set_text(home_status,
            model.values[GENERATOR_DUTY] == previous_duty ? "AJUSTES" : "Duty ajustado");
        refresh_home();
    } else {
        lv_label_set_text(home_status, "Onda indisponivel");
    }
}

static void open_parameter(lv_event_t *event)
{
    generator_parameter_t parameter = (generator_parameter_t)(uintptr_t)lv_event_get_user_data(event);
    if (!generator_begin_edit(&model, parameter)) return;
    const generator_parameter_info_t *info = generator_parameter_info(parameter);
    lv_label_set_text(adjust_title, info->name);
    lv_label_set_text_fmt(adjust_wave, "%s  /  ajustar parametro", wave_names[model.wave]);
    if (parameter == GENERATOR_OFFSET || parameter == GENERATOR_DUTY) {
        char text[24];
        int32_t minimum, maximum;
        generator_parameter_limits(&model, parameter, &minimum, &maximum);
        format_value(parameter, minimum, text, sizeof(text));
        lv_label_set_text(minimum_label, text);
        format_value(parameter, maximum, text, sizeof(text));
        lv_label_set_text(maximum_label, text);
    } else {
        lv_label_set_text(minimum_label, info->minimum_text);
        lv_label_set_text(maximum_label, info->maximum_text);
    }
    lv_obj_align(maximum_label, LV_ALIGN_TOP_RIGHT, -16, 109);
    refresh_adjustment(true);
    lv_obj_add_flag(home_panel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(adjust_panel, LV_OBJ_FLAG_HIDDEN);
}

static void close_parameter(lv_event_t *event)
{
    if ((uintptr_t)lv_event_get_user_data(event) != 0U) {
        if (!generator_save(&model)) {
            if (!show_frequency_duty_warning()) {
                lv_label_set_text(step_label, "Falha ao salvar");
                lv_obj_align(step_label, LV_ALIGN_TOP_MID, 0, 173);
            }
            return;
        }
    } else {
        generator_cancel(&model);
    }
    refresh_home();
    lv_obj_add_flag(adjust_panel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(home_panel, LV_OBJ_FLAG_HIDDEN);
}

static void slider_changed(lv_event_t *event)
{
    (void)event;
    generator_set_slider(&model, lv_slider_get_value(slider));
    refresh_adjustment(false);
}

static void nudge_value(lv_event_t *event)
{
    const lv_event_code_t code = lv_event_get_code(event);
    if (code != LV_EVENT_PRESSED && code != LV_EVENT_LONG_PRESSED_REPEAT) return;
    generator_nudge(&model, (uintptr_t)lv_event_get_user_data(event) == 0U ? -1 : 1);
    refresh_adjustment(true);
}

static void create_home(void)
{
    lv_obj_t *title = make_label(home_panel, "Gerador de Funcoes", &lv_font_montserrat_20, INK);
    lv_obj_set_pos(title, 12, 9);
    home_status = make_label(home_panel, "AJUSTES", &lv_font_montserrat_12, ACCENT);
    lv_obj_align(home_status, LV_ALIGN_TOP_RIGHT, -12, 15);

    for (unsigned index = 0; index < GENERATOR_WAVE_COUNT; index++) {
        lv_obj_t *button = make_button(home_panel, 8 + (int32_t)index * 78, 40, 70, 52, PAPER);
        wave_buttons[index] = button;
        lv_obj_set_style_border_width(button, 1, 0);
        lv_obj_add_event_cb(button, select_wave, LV_EVENT_CLICKED, (void *)(uintptr_t)index);
        lv_obj_t *line = lv_line_create(button);
        wave_lines[index] = line;
        lv_line_set_points(line, wave_points[index], wave_point_counts[index]);
        lv_obj_set_pos(line, 14, 7);
        lv_obj_set_style_line_width(line, 2, 0);
        lv_obj_set_style_line_rounded(line, true, 0);
        wave_labels[index] = make_label(button, wave_names[index], &lv_font_montserrat_12, MUTED);
        lv_obj_align(wave_labels[index], LV_ALIGN_BOTTOM_MID, 0, -6);
    }

    for (unsigned index = 0; index < GENERATOR_PARAMETER_COUNT; index++) {
        const generator_parameter_info_t *info = generator_parameter_info((generator_parameter_t)index);
        lv_obj_t *button = make_button(home_panel, 8 + (int32_t)(index % 2U) * 156,
            100 + (int32_t)(index / 2U) * 68, 148, 62, PAPER);
        parameter_buttons[index] = button;
        lv_obj_set_style_border_width(button, 1, 0);
        lv_obj_set_style_border_color(button, lv_color_hex(BORDER), 0);
        lv_obj_set_style_bg_color(button, lv_color_hex(0xE9EEF3), LV_STATE_DISABLED);
        lv_obj_t *name = make_label(button, info->name, &lv_font_montserrat_14, MUTED);
        lv_obj_set_pos(name, 10, 7);
        parameter_values[index] = make_label(button, "", &lv_font_montserrat_20, INK);
        lv_obj_set_pos(parameter_values[index], 10, 30);
        lv_obj_add_event_cb(button, open_parameter, LV_EVENT_CLICKED, (void *)(uintptr_t)index);
    }
    refresh_home();
}

static void create_adjustment(void)
{
    adjust_title = make_label(adjust_panel, "", &lv_font_montserrat_20, INK);
    lv_obj_set_pos(adjust_title, 12, 10);
    adjust_wave = make_label(adjust_panel, "", &lv_font_montserrat_12, MUTED);
    lv_obj_set_pos(adjust_wave, 12, 37);
    adjust_value = make_label(adjust_panel, "", &lv_font_montserrat_28, INK);
    minimum_label = make_label(adjust_panel, "", &lv_font_montserrat_12, MUTED);
    lv_obj_set_pos(minimum_label, 16, 109);
    maximum_label = make_label(adjust_panel, "", &lv_font_montserrat_12, MUTED);

    for (unsigned index = 0; index < 2U; index++) {
        lv_obj_t *button = make_button(adjust_panel, index == 0 ? 12 : 260, 128, 48, 44, PAPER);
        lv_obj_set_style_border_width(button, 1, 0);
        lv_obj_set_style_border_color(button, lv_color_hex(BORDER), 0);
        lv_obj_t *label = make_label(button, index == 0 ? "-" : "+", &lv_font_montserrat_28, INK);
        lv_obj_center(label);
        lv_obj_add_event_cb(button, nudge_value, LV_EVENT_ALL, (void *)(uintptr_t)index);
    }

    slider = lv_slider_create(adjust_panel);
    lv_obj_set_pos(slider, 84, 144);
    lv_obj_set_size(slider, 152, 12);
    lv_slider_set_range(slider, 0, 1000);
    lv_obj_set_ext_click_area(slider, 20);
    lv_obj_set_style_bg_color(slider, lv_color_hex(BORDER), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider, lv_color_hex(ACCENT), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, lv_color_hex(ACCENT_DARK), LV_PART_KNOB);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_KNOB);
    lv_obj_set_style_pad_all(slider, 8, LV_PART_KNOB);
    lv_obj_add_event_cb(slider, slider_changed, LV_EVENT_VALUE_CHANGED, NULL);
    step_label = make_label(adjust_panel, "", &lv_font_montserrat_12, MUTED);

    for (unsigned index = 0; index < 2U; index++) {
        lv_obj_t *button = make_button(adjust_panel, 12 + (int32_t)index * 154, 195,
            142, 36, index == 0 ? PAPER : ACCENT);
        lv_obj_set_style_border_width(button, index == 0 ? 1 : 0, 0);
        lv_obj_set_style_border_color(button, lv_color_hex(BORDER), 0);
        if (index != 0) lv_obj_set_style_bg_color(button, lv_color_hex(ACCENT_DARK), LV_STATE_PRESSED);
        lv_obj_t *label = make_label(button, index == 0 ? "Cancelar" : "Salvar",
            &lv_font_montserrat_14, index == 0 ? INK : PAPER);
        lv_obj_center(label);
        lv_obj_add_event_cb(button, close_parameter, LV_EVENT_CLICKED, (void *)(uintptr_t)index);
    }
}

bool generator_ui_create(void)
{
    if (!generator_model_init(&model)) return false;
    lv_obj_t *screen = lv_screen_active();
    style_box(screen, BACKGROUND, 0);
    home_panel = lv_obj_create(screen);
    style_box(home_panel, BACKGROUND, 0);
    lv_obj_set_size(home_panel, 320, 240);
    adjust_panel = lv_obj_create(screen);
    style_box(adjust_panel, BACKGROUND, 0);
    lv_obj_set_size(adjust_panel, 320, 240);
    lv_obj_add_flag(adjust_panel, LV_OBJ_FLAG_HIDDEN);
    create_home();
    create_adjustment();
    return true;
}

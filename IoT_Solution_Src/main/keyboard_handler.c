#include "keyboard_handler.h" // Header file for keyboard handling functions

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "class/hid/hid_device.h" // lib for HID
//#include "hid.h" // for HID keycode definitions

#define MOD_SHIFT_LEFT  0x02

// Delay removed to avoid lint-time config issues; host typically handles debouncing
#define KBD_DELAY_MS(ms) do { (void)(ms); } while (0)

uint8_t char_to_hid(char c, uint8_t *out_modifiers){
    if (out_modifiers) *out_modifiers = 0;
    if (c == 0) return HID_KEY_NONE;

    // letters
    if ('a' <= c && c <= 'z') {
        return (uint8_t)(HID_KEY_A + (c - 'a')); // HID_KEY_A = 0x04
    }
    if ('A' <= c && c <= 'Z') {
        if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT;
        char lower = (char)(c - 'A' + 'a');
        return (uint8_t)(HID_KEY_A + (lower - 'a'));
    }

    // digits
    if ('1' <= c && c <= '9') {
        return (uint8_t)(HID_KEY_1 + (c - '1')); // HID_KEY_1 = 0x1E
    }
    if (c == '0') return HID_KEY_0;

    // common simple keys
    if (c == ' ') return HID_KEY_SPACE;
    if (c == '\n' || c == '\r') return HID_KEY_ENTER;
    if (c == '\t') return HID_KEY_TAB;
    if (c == '\b') return HID_KEY_BACKSPACE;

    // punctuation & symbols (map common ones)
    switch (c) {
        case '-': return HID_KEY_MINUS;                 // 0x2D
        case '_': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_MINUS;
        case '=': return HID_KEY_EQUAL;                 // 0x2E
        case '+': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_EQUAL;
        case '[': return HID_KEY_BRACKET_LEFT;          // 0x2F
        case '{': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_BRACKET_LEFT;
        case ']': return HID_KEY_BRACKET_RIGHT;         // 0x30
        case '}': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_BRACKET_RIGHT;
        case '\\': return HID_KEY_BACKSLASH;            // 0x31
        case '|': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_BACKSLASH;
        case ';': return HID_KEY_SEMICOLON;             // 0x33
        case ':': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_SEMICOLON;
        case '\'': return HID_KEY_APOSTROPHE;           // 0x34
        case '\"': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_APOSTROPHE;
        case '`': return HID_KEY_GRAVE;                 // 0x35
        case '~': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_GRAVE;
        case ',': return HID_KEY_COMMA;                 // 0x36
        case '<': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_COMMA;
        case '.': return HID_KEY_PERIOD;                // 0x37
        case '>': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_PERIOD;
        case '/': return HID_KEY_SLASH;                 // 0x38
        case '?': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_SLASH;

        case '!': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_1;
        case '@': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_2;
        case '#': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_3;
        case '$': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_4;
        case '%': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_5;
        case '^': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_6;
        case '&': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_7;
        case '*': if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_8;
        case '(' : if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_9;
        case ')' : if (out_modifiers) *out_modifiers = MOD_SHIFT_LEFT; return HID_KEY_0;

        // add more special cases if needed
        default:
            return HID_KEY_NONE; // không ánh xạ
    }
}

void send_one_char(char c){
    // Ensure HID interface is ready
    if (!tud_hid_ready()) {
        return;
    }

    uint8_t modifiers = 0;
    uint8_t key = char_to_hid(c, &modifiers);
    if (key == HID_KEY_NONE) {
        return; // Not mappable, skip
    }

    uint8_t keycode[6] = {0};
    keycode[0] = key;

    // Press key
    tud_hid_n_keyboard_report(HID_ITF_PROTOCOL_KEYBOARD, 0, modifiers, keycode);
    vTaskDelay(pdMS_TO_TICKS(20));  // Hold key for 20ms
    
    // Release key
    tud_hid_n_keyboard_report(HID_ITF_PROTOCOL_KEYBOARD, 0, 0, NULL);
    vTaskDelay(pdMS_TO_TICKS(30));  // Wait 30ms before next key
}

void send_string(const char* str) {
    if (!str) return;
    for (const char* p = str; *p; ++p) {
        send_one_char(*p);
    }
}

void send_win_key(uint8_t key) {
    // Ensure HID interface is ready
    if (!tud_hid_ready()) {
        return;
    }

    uint8_t keycode[6] = {0};
    keycode[0] = key;

    // Press Windows + key together (hold both keys)
    // 0x08 = Left GUI (Windows key)
    tud_hid_n_keyboard_report(HID_ITF_PROTOCOL_KEYBOARD, 0, 0x08, keycode);
    
    // Small delay to ensure the key combination is registered
    vTaskDelay(pdMS_TO_TICKS(50));
    
    // Release all keys
    tud_hid_n_keyboard_report(HID_ITF_PROTOCOL_KEYBOARD, 0, 0, NULL);
}

void send_enter(void) {
    if (!tud_hid_ready()) {
        return;
    }

    uint8_t keycode[6] = {0};
    keycode[0] = HID_KEY_ENTER;

    // Press Enter
    tud_hid_n_keyboard_report(HID_ITF_PROTOCOL_KEYBOARD, 0, 0, keycode);
    vTaskDelay(pdMS_TO_TICKS(20));  // Hold key for 20ms
    
    // Release Enter
    tud_hid_n_keyboard_report(HID_ITF_PROTOCOL_KEYBOARD, 0, 0, NULL);
}


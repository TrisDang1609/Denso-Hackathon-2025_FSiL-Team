#ifndef KEYBOARD_HANDLER_H
#define KEYBOARD_HANDLER_H

#include <stdint.h>

// Map 1 character to HID keycode and output modifiers (e.g., Shift)
uint8_t char_to_hid(char c, uint8_t *out_modifiers);

// Send a single character via TinyUSB HID keyboard
void send_one_char(char c);

// Send a null-terminated string via TinyUSB HID keyboard
void send_string(const char* str);

#endif // KEYBOARD_HANDLER_H

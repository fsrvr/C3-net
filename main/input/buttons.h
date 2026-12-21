#pragma once
#include <stdbool.h>
#include "freertos/FreeRTOS.h"

typedef enum {
    BTN_EVT_UP,
    BTN_EVT_DOWN,
    BTN_EVT_SELECT,
    BTN_EVT_UP_LONG,
    BTN_EVT_DOWN_LONG,
    BTN_EVT_SELECT_LONG,
    BTN_EVT_UP_PRESS,
    BTN_EVT_DOWN_PRESS,
    BTN_EVT_SELECT_PRESS,
} btn_event_t;

void buttons_init(void);
bool buttons_get_event(btn_event_t *evt, TickType_t timeout);
void buttons_flush(void);

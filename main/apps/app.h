#pragma once
#include "input/buttons.h"

typedef struct app {
    const char *name;
    void (*enter)(void);
    void (*leave)(void);
    void (*event)(btn_event_t evt);
    void (*tick)(void);
    bool (*exit_requested)(void);
} app_t;

extern const app_t app_deauth;
extern const app_t app_beacon_flood;
extern const app_t app_rogue_ap;
extern const app_t app_evil_portal;
extern const app_t app_guardian;
extern const app_t app_ble_spam;
extern const app_t app_ble_android;
extern const app_t app_ble_auto;
extern const app_t app_ble_google;
extern const app_t app_ble_xiaomi;
extern const app_t app_ble_other;
extern const app_t app_ble_all_android;
extern const app_t app_games;

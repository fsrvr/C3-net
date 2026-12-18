#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

#define PORTAL_SITE_GENERIC (-1)

typedef enum {
    PORTAL_SITE_GOOGLE = 0,
    PORTAL_SITE_YAHOO,
    PORTAL_SITE_INSTAGRAM,
    PORTAL_SITE_FACEBOOK,
    PORTAL_SITE_COUNT,
} portal_site_t;

esp_err_t portal_start(void);
void portal_stop(void);
void portal_reset(void);
void portal_set_site(int site);
const char *portal_site_name(int site);
void portal_get_status(bool *dns_up, bool *http_up);
int portal_cred_count(void);
void portal_get_last_cred(char *user, size_t user_len, char *pass, size_t pass_len);

#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

esp_err_t portal_start(void);
void portal_stop(void);
void portal_reset(void);
void portal_get_status(bool *dns_up, bool *http_up);
int portal_cred_count(void);
void portal_get_last_cred(char *user, size_t user_len, char *pass, size_t pass_len);

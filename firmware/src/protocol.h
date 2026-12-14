#pragma once
#include "config.h"
/* Single serial task, two transports (UART0 and USB Serial/JTAG). */
cJSON *respond(const cJSON *request, int port);

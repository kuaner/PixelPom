#include "esp_private/periph_ctrl.h"
#include "protocol.h"
#include "connection.h"
#include "driver/uart.h"
#include "hal/usb_serial_jtag_ll.h"
#include "hal/usb_fsls_phy_ll.h"
#include "freertos/task.h"
#include <string.h>
#include <stdlib.h>

typedef struct {
    char data[2048];
    unsigned length;
    int64_t last;
} line_t;
static line_t line[2];
/* On S3 a computer can send its first command before the driver ISR exists.
 * IDF 5.2 may then clear the receive edge while leaving a full endpoint.
 * We own USB (no SDK console), so drain the level-triggered FIFO directly.
 * Keep packets short to flush a final 64-byte multiple on desktop hosts. */
static void usb_reply(const char *s, size_t length) {
    int64_t until = monotonic_ms() + 500;
    while (length && monotonic_ms() < until) {
        size_t n = usb_serial_jtag_ll_write_txfifo((const uint8_t *)s, length < 63 ? length : 63);
        if (!n) {
            vTaskDelay(1);
            continue;
        }
        usb_serial_jtag_ll_txfifo_flush();
        length -= n;
        s += n;
    }
}
static void handle(int port, char *text) {
    if (strncmp(text, "PP1 ", 4))
        return;
    cJSON *r = cJSON_Parse(text + 4);
    if (!r)
        return;
    cJSON *reply = respond(r, port);
    cJSON_Delete(r);
    if (!reply)
        return;
    char out[1536] = "PP1 ";
    if (cJSON_PrintPreallocated(reply, out + 4, sizeof(out) - 6, false)) {
        size_t n = strlen(out);
        out[n++] = '\n';
        if (port)
            usb_reply(out, n);
        else
            uart_write_bytes(UART_NUM_0, out, n);
    }
    cJSON_Delete(reply);
}
static void input(int port, const char *bytes, int count) {
    if (count <= 0)
        return;
    line_t *l = &line[port];
    int64_t now = monotonic_ms();
    if (now - l->last > 2500)
        l->length = 0;
    l->last = now;
    for (int j = 0; j < count; j++) {
        char c = bytes[j];
        if (c == '\n') {
            if (l->length < sizeof(l->data)) {
                l->data[l->length] = 0;
                handle(port, l->data);
            }
            memset(l->data, 0, l->length);
            l->length = 0;
        } else if (c != '\r' && l->length < sizeof(l->data))
            l->data[l->length++] = c;
    }
}
void serial_service(void) {
    uart_config_t cfg = {.baud_rate = 115200,
                         .data_bits = UART_DATA_8_BITS,
                         .parity = UART_PARITY_DISABLE,
                         .stop_bits = UART_STOP_BITS_1,
                         .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
                         .source_clk = UART_SCLK_DEFAULT};
    bool uart = uart_param_config(UART_NUM_0, &cfg) == ESP_OK &&
                uart_set_pin(UART_NUM_0, 43, 44, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) == ESP_OK &&
                uart_driver_install(UART_NUM_0, 4096, 0, 0, NULL, 0) == ESP_OK;
    PERIPH_RCC_ATOMIC() { usb_serial_jtag_ll_enable_bus_clock(true); }
    usb_fsls_phy_ll_int_jtag_enable(&USB_SERIAL_JTAG);
    char buf[512];
    for (;;) {
        if (uart)
            input(0, buf, uart_read_bytes(UART_NUM_0, buf, sizeof(buf), 0));
        int n = usb_serial_jtag_ll_read_rxfifo((uint8_t *)buf, sizeof(buf));
        if (n)
            input(1, buf, n);
        else
            vTaskDelay(pdMS_TO_TICKS(2));
    }
}
